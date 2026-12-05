# Segnafoto — architettura, schema elettrico v0 e BOM

> Revisione 8 · 2026-12-04 · **PCB più corto, batteria fuori scheda**: PCB **65 × 146 mm** (prima 65 × 170); batteria 102050 **oltre il bordo basso**, sullo stesso piano e non sovrapposta, linguette piegate su pad al bordo (gioco bordo–batteria ⚠ da fissare con l'involucro); **USB-C sul fianco destro** (scasso laterale), vicino all'alimentazione; bobina NFC sotto il display a sinistra, ≥ 6 mm dalla batteria; tasti in fila tra bobina e bordo basso. Modulo: **resta MDBT50Q-1MV2** (2,05 mm); l'unico modulo nRF52840 più basso con tutti i pin necessari (Insight SiP ISP1807, 8 × 8 × 1,0 mm) richiede via nei pad interni e quindi un PCB a 4 strati: valutato per la v2.
> Revisione 7 · 2026-12-03 · **H-03, scelte del PCB**: D4 = onsemi **ESD5Z5.0T1G** (SOD-523, VRWM 5,0 V, VBR min 6,2 V; datasheet onsemi rev. 16); FPC del display con **piega a S** verso il lato componenti: visto dal fronte pin 1 a sinistra (spec p.6), visto dal lato componenti **pin 1 a destra** (⚠ piega e contatti da provare in P-03); **Q3** (sensore fronte) sul lato del display, saldato a mano; pad esposto della flash non collegato; bobina NFC 35 × 19 mm, 6 spire 0,4/0,3 mm (≈ 1,6 µH stimati ⚠ taratura); batteria ⚠ da misurare.
> Revisione 6 · 2026-12-03 · **P-02: meccanica del display dallo STEP osptek** `T037A02.STEP` (§1): area attiva **51,60 × 77,04 mm** (rettangolo segnato sul vetro; sostituisce 52,13 × 78,19 calcolata, ⚠ conferma a calibro in P-03); FPC largo 26,0 mm, contatti 0,40 × 1,95 mm passo 0,8 mm, sporge 20,0 mm dal vetro.
> Revisione 5 · 2026-12-03 · ricontrollo dello schema: **tolto C2** (su VBUS resta solo C1 10 µF: USB 2.0 ≤ 10 µF, e copre il minimo 4,7 µF del MCP73831); **aggiunto JP1** ponticello a saldare chiuso tra BT1+ (`VBAT_CELL`) e `VBAT`, per misurare la corrente.
> Revisione 4 · 2026-12-03 · **H-02: schema KiCad** (`hardware/kicad/`). Nuovi: **D4** TVS su VBUS (MPN ⚠ in H-03), **R20/R21** partitore su STAT → `CHG_STAT` (STAT esce a VBUS in carica completa), **R22 + C42** avvio lento di Q2 e R8 spostata su `EPD_PWR_EN`, **C43/C44** DNP taratura NFC, **AE1** antenna NFC (solo rame). Pin 9 (pad esposto) della flash non collegato ⚠.
> Revisione 3 · 2026-12-03 · **H-01: dati verificati su datasheet** (spec T037A02 A0, schema adattatore osptek V1.0, Raytac Ver. K, datasheet componenti). Booster: L1 10 µH, nuova R17 gate; mappa dei 20 condensatori display; U5 SA0 → 3V0; tasti 0,55 mm; VBUS 10 µF + R18/R19 27 Ω; U8 protegge solo D+/D−; modulo 2,05 mm, DCCH libero.
> Revisione 2 · 2026-12-03 · coerenza: §1 aggiornata al pannello Spectra 6 (refresh, dimensione foto, MOSFET booster), resistenza booster R9 in §5.6, antirimbalzo rinumerato C39–C41, tempi di refresh in §4/§7 segnati ⚠, contorno 65×170 mm in §8.
> Revisione 1 · 2026-12-03 · **display cambiato: osptek EPD037A02, 3,7" E Ink Spectra 6 (6 colori), 480×720 verticale, JD7601** (dati dalla scheda prodotto Taobao, specifica A0 2025.11).
> Revisione 0 · 2026-12-02 · bozza di progettazione, **da verificare sui datasheet prima di sbrogliare**.
> Le voci marcate ⚠ hanno un dato non confermato (altezza, valore o codice) da ricontrollare.

---

## 1. Verdetto sulla bozza

L'idea è solida: l'e-ink consuma solo quando cambia immagine, quindi un segnalibro che si aggiorna poche volte al giorno può durare **mesi** con una batteria minuscola. Però la BOM della bozza ha alcuni errori e alcune scelte che complicano il progetto senza dare vantaggi.

### Problemi da correggere

| # | Problema nella bozza | Perché è un problema | Correzione |
|---|---|---|---|
| 1 | **Refresh "qualche secondo"** | I pannelli a colori sono lenti: i 4 colori (B/W/R/Y) impiegano **16–25 s** per un refresh completo (GDEY029F51: 25 s; GDEY029F52: 16 s full, 11 s fast); lo Spectra 6 EPD037A02 non dichiara il tempo, tipico **15–30 s** ⚠ (da misurare). | La UX va progettata attorno a questo: il cambio foto parte quando apri il libro, mentre già leggi. Niente animazioni o menu complessi. |
| 2 | **Il tempo letto mostrato "alla chiusura"** | A libro chiuso il segnalibro è tra le pagine: nessuno vede lo schermo. Mostrare il tempo e poi rimettere la foto significa 2 refresh (≈30–60 s) che nessuno vede. | Alla chiusura disegni **una sola schermata**: foto + striscia in basso con "oggi 34 min · totale libro 6 h 12". La vedi quando riapri il libro. Poi alla riapertura passa alla foto successiva. |
| 3 | **Display 1.54" flessibile GDEM0154I61** | È a 4 *grigi*, non a 4 colori. Non soddisfa il requisito. | Scartato. |
| 4 | **Booster del display incompleto** | La bozza elenca induttore, diodi e resistori ma **manca il MOSFET** (Si1308EDL nello schema di riferimento DESPI-C02): senza, il pannello non genera le tensioni di pilotaggio. | Aggiunto in BOM: **Si1304BDL**, quello della BOM di riferimento osptek per l'EPD037A02 (§5.6, §6.1). |
| 5 | **ST25DV (NFC esterno)** | Il **nRF52840 ha già una periferica NFC-A tag integrata** (pin NFC1/NFC2). Serve solo l'antenna disegnata sul PCB e 2 condensatori. Può anche risvegliare il chip dallo spegnimento. | Eliminato un chip. |
| 6 | **Slot microSD** | Una foto 480×720 a 4 bit/pixel pesa **172,8 KB**. Una flash QSPI da 32 MB (WSON-8, ~0,75 mm di spessore) ne contiene ~190 (§5.5). La SD aggiunge 1,3 mm, costo, consumo a riposo e un punto meccanico fragile. | Sostituita con flash QSPI; le foto si caricano via **USB come chiavetta** (drag-and-drop dal PC) o via BLE dal telefono. SD tenuta come variante B opzionale. |
| 7 | **ESP32-C3 chip nudo / nRF52832** | ESP32: picchi Wi-Fi ~350 mA (pessimi per una LiPo sottile), niente NFC, niente USB device "vero". nRF52832: niente USB. Chip nudi RF: serve progettare la rete d'antenna. | **Modulo nRF52840** (BLE + USB + NFC + bassissimo consumo, RF già certificata). |
| 8 | **Sensore luce OPT3007 (PicoStar 0,23 mm)** | Non assemblabile in PCBA economica. Inoltre **un solo sensore** sbaglia: se appoggi il segnalibro a faccia in giù sul tavolo mentre leggi, crede che il libro sia chiuso. | **2 fototransistor** minuscoli (uno per faccia) + **accelerometro** per risvegliarsi al movimento. |
| 9 | **Pulsanti** | Tra le pagine di un libro chiuso la pressione può premere i tasti. | Tasti incassati + firmware che ignora i tasti quando è buio. |
| 10 | **Batterie 30 mAh o 600 mAh** | 30 mAh (0,4 mm) è fragile e carica a 15 mA; 600 mAh (49×65 mm) è enorme. Il consumo reale è ~0,5 mAh/giorno (vedi §4). | Cella **~100 mAh, 1,0–1,5 mm**, con protezione integrata: ~6 mesi di autonomia. |

### Limite fisico da conoscere: la palette

Un pannello 4 colori ha **nero, bianco, rosso, giallo**: niente blu né verde. **Dalla rev. 1 si usa un pannello Spectra 6** (nero, bianco, rosso, giallo, blu, verde), l'osptek EPD037A02 da 3,7" a 234 PPI, che costa come un 4 colori (≈ ¥58). Le foto restano ditherate, ma con blu e verde cielo, mare e prati diventano leggibili.

### Dati chiave del display EPD037A02 (scheda del venditore, specifica A0, STEP osptek)
| Voce | Valore |
|---|---|
| Ingombro / area attiva | 58,00 × 85,64 mm / **51,60 × 77,04 mm** (area attiva dallo STEP `T037A02.STEP`: margini 3,20 ai lati, 2,55 in alto, 6,05 sul lato FPC; ⚠ conferma a calibro in P-03; la specifica A0 dice "TBD") |
| Spessore / peso | 0,85 ± 0,15 mm (0,90 con pellicola) / 8,5 g |
| Controller | JD7601 (dal codice di esempio ufficiale osptek; la specifica A0 lo dà "TBD") |
| Interfaccia | SPI 4 fili (BS0 = basso), BUSY basso = sta aggiornando, alto = libero (dal driver osptek: la spec A0 si contraddice tra p.7 e p.8) |
| Alimentazione | VDD 2,4–3,6 V (tipico 3,0 V) → **coincide con il nostro rail a 3,0 V** |
| FPC | 32 pin, passo 0,8 mm (contatti 0,40 × 1,95 mm, interasse estremi 24,8 mm), largo 26,0 mm in fondo, sporge 20,0 mm dal vetro (STEP), uscita in basso, **da saldare** (niente connettore), zona di piega 2,1 mm |
| Temperatura | 0–50 °C (qualità garantita 0–35 °C), umidità 45–70 % RH |
| Raccomandazione | un refresh completo ogni 24 h |
| Tempo di refresh / consumo | **non dichiarati** ⚠ (Spectra 6 tipico 15–30 s) |
| Documentazione | GitHub `display-epd-3.7inch-480x720`, specifica T037A02 (21 pag.), CAD STEP (letto in P-02), schema scheda adattatore in JLC EDA, esempio `esp32s3-jd7601-spi` |

---

## 2. Architettura raccomandata (v1)

```
                    ┌──────────────────────────── PCB 0,8 mm FR-4 ───────────────────────────┐
 USB-C (mid-mount) ─┤ VBUS ─┬─► Caricatore MCP73831 ─► LiPo 100 mAh (con PCM)                │
   D+/D- ───────────┤       │                              │                                 │
                    │       └─► nRF VBUS (rileva USB)      ▼                                 │
                    │                               LDO TPS7A02 3,0 V (25 nA Iq)             │
                    │                                      │ rail 3V0                        │
                    │   ┌──────────────────────────────────┼─────────────────────────────┐   │
                    │   │        Modulo nRF52840 (MDBT50Q-1MV2)                          │   │
                    │   │  USB ◄─ D+/D-       QSPI ─► Flash 32 MB (foto)                 │   │
                    │   │  SPI ─► Display 3,7" 6 colori EPD037A02 (FPC 32p + booster)    │   │
                    │   │  I2C ─► Accelerometro LIS2DW12 (INT → risveglio)               │   │
                    │   │  ADC ◄─ 2× fototransistor (fronte/retro), partitore batteria   │   │
                    │   │  NFC1/2 ─► antenna a spirale sul PCB                           │   │
                    │   │  GPIO ◄─ 3 tasti + reset · GPIO ─► piezo (opzionale)           │   │
                    │   │  32,768 kHz XTAL (RTC preciso per il timer di lettura)         │   │
                    │   └────────────────────────────────────────────────────────────────┘   │
                    └────────────────────────────────────────────────────────────────────────┘
```

### Perché queste scelte

- **nRF52840 in modulo**: ~2–3 µA in sleep con RTC acceso, BLE per il telefono, **USB nativa** (il segnalibro si presenta al PC come chiavetta per copiare le foto e per aggiornare il firmware via bootloader UF2), **NFC integrato**. Il modulo ha già antenna e quarzo da 32 MHz: niente taratura RF. Con Zephyr/nRF Connect SDK o Arduino (core Adafruit) hai tutto: USB MSC, BLE, NFC, QSPI.
- **Trasferimento foto dal telefono**: **NFC per l'avvio, BLE per i dati**. Avvicini il telefono → il tag NFC apre una pagina web → la pagina fa il dithering della foto e la invia via Web Bluetooth (funziona su Chrome Android e desktop senza installare app; su iPhone serve il browser Bluefy o un'app nativa). Il trasferimento dati via NFC puro è lento e richiede comunque un'app.
- **Rilevamento apertura**: l'accelerometro dorme a <1 µA e genera un interrupt quando il libro viene mosso → l'MCU si sveglia, legge i due fototransistor → se una faccia vede luce, il libro è aperto. Durante la lettura controlla ogni ~10 s. Se non c'è movimento per 15–20 min mette in pausa il timer (segnalibro dimenticato sul tavolo).
- **Alimentazione a 3,0 V** (non 3,3): sfrutti la batteria fino a ~3,1 V; display, flash e sensori lavorano tutti a 3,0 V.
- **Assemblaggio su un solo lato**: tutti i componenti sul retro, il display incollato sul fronte. Assemblaggio più economico e fronte perfettamente piatto.

### Stackup meccanico stimato

| Variante | Composizione | Spessore elettronica |
|---|---|---|
| **A – semplice** | display 0,85 + biadesivo 0,1 + PCB 0,8 + modulo 2,05 (Raytac Ver. K p.7) | **≈ 3,8 mm** |
| **B – display in finestra** | il display sta in una finestra fresata nel PCB, il FPC si ripiega sul retro; batteria oltre il bordo basso del PCB, sullo stesso piano (rev. 8) | **≈ 2,9 mm** (dettato da PCB + modulo) |
| **C – v2 chip-down** | nRF52833 QFN40 saldato direttamente (niente modulo), PCB 0,6 mm | **≈ 1,8–2,0 mm** (serve progettare l'RF) |

Consiglio: **v1 = variante B**, poi passi a C solo se la v1 funziona.

Formato (rev. 8): **PCB 65 × 146 mm** + batteria 102050 oltre il bordo basso (20 mm più il gioco), display 3,7" verticale in alto (58 × 85,64 mm, FPC che esce verso il basso e si salda sul PCB), antenna NFC sotto il display **senza rame né batteria sotto o sopra** e ≥ 5 mm dalla batteria, USB-C sul fianco destro.

---

## 3. Funzionalità extra consigliate (tutte senza hardware aggiuntivo salvo dove indicato)

| Priorità | Funzione | Note |
|---|---|---|
| ★★★ | **Statistiche di lettura** | Totale per libro, minuti di oggi, media, **serie di giorni consecutivi** (streak), obiettivo giornaliero con barra di avanzamento. Salvate in flash. |
| ★★★ | **Schermata di chiusura** | Foto + striscia "oggi 34 min · streak 12 gg · totale 6 h 12". Un solo refresh. |
| ★★★ | **Stima "tempo per finire il libro"** | Alla chiusura inserisci la pagina con i tasti (o dall'app): il segnalibro calcola pagine/ora e mostra "ti mancano ~3 h 20". |
| ★★☆ | **Profili per libro** | Imposti titolo e numero di pagine dall'app; storico per libro, esportabile in CSV verso il telefono. |
| ★★☆ | **Album / cartelle** | Cartelle sulla flash (famiglia, viaggi…), scelta col tasto MODE. |
| ★★☆ | **Blocca foto** | Pressione lunga su un tasto: la foto non cambia finché non la sblocchi. |
| ★★☆ | **Messaggio regalo** | Chi ti regala il segnalibro carica una foto o una dedica nascosta che appare solo alla prima apertura del libro. |
| ★★☆ | **Pausa occhi (20-20-20)** | Dopo N minuti beep del piezo (opzionale) o, in modalità silenziosa, nulla: l'avviso compare nella schermata di chiusura. |
| ★☆☆ | **Citazioni salvate** | Dall'app salvi una frase del libro, che può comparire al posto della foto. |
| ★☆☆ | **Livello batteria** | Icona nella striscia di stato + avviso "caricami" a <15 %. |
| ★☆☆ | **"Dov'è il mio libro?"** | Advertising BLE ogni 2 s (+ ~10 µA); dall'app vedi se il libro è vicino. Disattivabile. |

**Da evitare**: retroilluminazione (spessore e consumo), vibrazione (motore troppo spesso), Wi-Fi.

---

## 4. Bilancio energetico (stima)

| Voce | Calcolo | mAh/giorno |
|---|---|---|
| Sleep (nRF + RTC + accelerometro + LDO) | ~4 µA × 24 h | 0,10 |
| Refresh display | 8 refresh × 25 s × ~5 mA ⚠ (tempo e corrente dello Spectra 6 non dichiarati: rifare con le misure) | 0,28 |
| Controlli di luce durante la lettura | 1 h/giorno, poco | 0,02 |
| BLE occasionale (invio foto) | | 0,05 |
| **Totale** | | **≈ 0,45** |

Con 100 mAh utili all'80 %: **≈ 6 mesi** tra una ricarica e l'altra. Anche una cella da 50 mAh durerebbe ~3 mesi.

---

## 5. Schema elettrico — prima bozza (netlist per blocchi)

### 5.1 Ingresso USB-C e protezione
- **J1** USB-C 16P mid-mount:
  - VBUS (A4/A9/B4/B9) → net `VBUS`.
  - GND (A1/A12/B1/B12) e schermo → `GND`.
  - CC1 (A5) → R1 5,1 kΩ → GND · CC2 (B5) → R2 5,1 kΩ → GND (il caricatore chiede 5 V da qualsiasi alimentatore).
  - D+ (A6, B6 uniti) → `USB_DP` · D− (A7, B7 uniti) → `USB_DM`.
- **U8** ESD TPD2E2U06DRL su `USB_DP` (IO1, pin 3) e `USB_DM` (IO2, pin 5), GND pin 4, pin 1-2 NC. Protegge solo le due linee dati.
- **D4** TVS 5 V tra `VBUS` (catodo) e GND: onsemi ESD5Z5.0T1G, SOD-523, VRWM 5,0 V, VBR min 6,2 V (sotto 7,0 V, max assoluto VDD MCP73831): il datasheet MCP73831 §6.1.1.2 la chiede per sorgenti collegate a caldo.
- **R18, R19** 27 Ω in serie su D+ e D− tra J1 e il modulo (riferimento USB Raytac §8.4, R30/R31).
- `VBUS` → C1 10 µF → GND (riferimento Raytac §8.4, C24; unico condensatore su VBUS, così il totale resta ≤ 10 µF come chiede USB 2.0); `VBUS` → pin VBUS del modulo nRF (rilevamento USB + regolatore USB interno).

### 5.2 Carica batteria
- **U2** MCP73831T-2ACI/OT: VDD = `VBUS` (C1 10 µF, vicino a U2: il datasheet chiede almeno 4,7 µF), VBAT = `VBAT` (C3 4,7 µF), PROG → R3 → GND.
  - I_carica = 1000 V / R_PROG → **R3 = 20 kΩ → 50 mA** (0,5 C su 100 mAh).
  - STAT → R4 1 kΩ → LED1 (rosso 0402) → `VBUS` (acceso = in carica); STAT → **R20** 82 kΩ → `CHG_STAT` → **R21** 100 kΩ → GND (STAT è push-pull: in carica completa vale VBUS ≈ 5 V; col partitore 5,5 V → 3,0 V). Firmware: nessun pull-up interno, `CHG_STAT` valido solo con VBUS presente; in alta impedenza (spegnimento / batteria assente) il livello è indefinito (≈ 1,9 V).
- **BT1** LiPo 3,7 V ~100 mAh con PCM integrato, linguette saldate su pad `VBAT_CELL`/`GND` (nessun connettore: risparmi 1–2 mm).
- **JP1** ponticello a saldare chiuso (rame, fuori BOM) tra `VBAT_CELL` e `VBAT`: si taglia la traccia per inserire l'amperometro (consumo in sleep, autonomia) e poi si richiude con una goccia di stagno.

### 5.3 Regolatore
- **U3** TPS7A0230 (3,0 V, 200 mA, Iq 25 nA): IN = `VBAT` (C4 1 µF), OUT = `3V0` (C5 1 µF), EN = IN.
- Misura batteria: `VBAT` → R5 10 MΩ → `VBAT_SENSE` → R6 10 MΩ → GND, C6 100 nF su `VBAT_SENSE` → AIN7. Consumo del partitore ≈ 0,2 µA.

### 5.4 Microcontrollore (U1, modulo MDBT50Q-1MV2)
- VDD (pin 28) e VDDH (pin 30) uniti a `3V0` (alimentazione < 3,6 V: Raytac §8.3 "Reg0 DC/DC and LDO disabled"), C7 10 µF + C8 100 nF vicino ai pin. **DCCH (pin 31) non collegato.** Quarzo 32 MHz e induttore DC/DC di REG1 sono già nel modulo: il DC/DC di REG1 si attiva da firmware senza parti esterne.
- **Y1** 32,768 kHz ABS07-32.768KHZ-9-T (C_L 9 pF, ESR max 70 kΩ, 3,2×1,5×0,9 mm) su XL1/XL2 (pin 17/18, P0.00/P0.01) con C9, C10 12 pF C0G (valori del riferimento Raytac). Il modulo non lo integra.
- **Reset**: P0.18 → SW4 → GND.
- **SWD**: SWDIO, SWDCLK, 3V0, GND, RESET su footprint Tag-Connect TC2030-NL (solo pad, altezza zero).

**Assegnazione pin** (verificata sulla lista Raytac dei pin "solo bassa frequenza": P0.02, P0.03, P0.09, P0.10, P0.28–P0.31, P1.01–P1.07, P1.10–P1.15 qui sono usati solo per segnali analogici, lenti o statici):

| Funzione | Pin | Note |
|---|---|---|
| QSPI SCK / CSN / IO0–IO3 | P0.19 / P0.17 / P0.20–P0.23 | come la nRF52840-DK |
| EPD SCK / MOSI / CS | P0.13 / P0.14 / P0.15 | SPI 4 MHz |
| EPD DC / RST / BUSY | P0.16 / P0.24 / P0.25 | BUSY in ingresso |
| EPD_PWR_EN | P1.00 | gate del load switch del display |
| I2C SDA / SCL | P0.26 / P0.27 | pull-up 10 kΩ |
| ACC_INT1 | P0.11 | sorgente di risveglio |
| ALS_FRONT / ALS_BACK | P0.02 (AIN0) / P0.03 (AIN1) | |
| ALS_EN | P0.28 | alimenta i fototransistor solo durante la misura |
| VBAT_SENSE | P0.31 (AIN7) | |
| BTN_MODE / BTN_NEXT / BTN_ACTION | P1.02 / P1.04 / P1.06 | a GND, pull-up interni |
| CHG_STAT | P1.09 | |
| BUZZER A / B | P0.06 / P0.08 | PWM in controfase (opzionale) |
| NFC1 / NFC2 | P0.09 / P0.10 | dedicati all'antenna |
| USB D+ / D− / VBUS | pin dedicati | |

### 5.5 Memoria foto
- Una foto 480×720 a 4 bit/pixel pesa **172,8 KB** → serve più memoria della rev. 0.
- **U4** W25Q256JV (32 MB ≈ 190 foto, 2,7–3,6 V, WSON-8 8×6 mm, 4-byte address supportato dalla QSPI del nRF52840): VCC = `3V0` + C11 100 nF; CS#, CLK, IO0–IO3 alla QSPI; R7 10 kΩ pull-up su CS#. Deep power-down (B9h) 1 µA tipico, 20 µA max (ICC2, datasheet W25Q256JV): resta su `3V0`; il firmware la mette sempre in power-down. Piedinatura WSON: 1 /CS, 2 IO1, 3 IO2, 4 GND, 5 IO0, 6 CLK, 7 IO3, 8 VCC.
- Alternativa: W25Q128JV (16 MB ≈ 95 foto) o tornare alla microSD (variante B, §6.5).
- **Firmware**: l'immagine non va tenuta tutta in RAM. Si legge dalla flash a blocchi da 4 KB e si invia al display riga per riga; la striscia statistiche (480×60 px ≈ 14 KB) si disegna in RAM e sostituisce le ultime righe.

### 5.6 Display EPD037A02 3,7" Spectra 6 + booster (dalla BOM di riferimento osptek)
- **Q2** load switch: P-MOSFET (es. DMG2305UX) tra `3V0` e `EPD_3V0`; `EPD_PWR_EN` (attivo basso) con R8 100 kΩ verso `3V0` → **R22** 47 kΩ → gate (`EPD_GATE`), **C42** 10 nF gate→`EPD_3V0`: rampa ≈ 0,75 ms, spunto ≈ 50 mA invece di collegare di colpo ≈ 12 µF (stime: misurare in bring-up, anche il primo avvio con la batteria). Elimina ogni consumo del pannello in sleep. Dopo l'accensione, **RST_N va sempre dato** prima di inviare comandi.
- **J2** = 32 pad saldabili passo 0,8 mm (FPC a saldare, niente connettore). Piedinatura verificata su specifica T037A02 p.6–7:

| Pin | Segnale | Pin | Segnale | Pin | Segnale | Pin | Segnale |
|---|---|---|---|---|---|---|---|
| 1 | VREFR | 9 | BUSY | 17 | GND | 25/26 | C24M / C24P |
| 2 | GDR | 10 | RST_N | 18 | VSL2 | 27/28 | C23M / C23P |
| 3 | RESE | 11 | DC | 19 | VSL3 | 29/30 | C22M / C22P |
| 4 | VDDL | 12 | CSB | 20 | VSH1 | 31/32 | C21M / C21P |
| 5 | VSH2 | 13 | SCL | 21 | VGH | | |
| 6 | VREFL | 14 | SDA | 22 | VSL1 | | |
| 7 | AVDDN | 15 | VDD (3,0 V) | 23 | VGL | | |
| 8 | BS0 | 16 | VSH3 | 24 | VCOM | | |

  - BS0 → GND (SPI 4 fili, 8 bit). VDD → `EPD_3V0`. SPI: CSB, DC, SCL, SDA, BUSY, RST_N all'MCU.
  - CS#: niente resistenza (l'adattatore osptek ha 10 kΩ da CS a GND, non presente nella spec: non montata).
  - **20 condensatori 1 µF/25 V X5R 0603 (C18–C37)**, assegnazione dallo schema adattatore V1.0 e spec fig. 9-1:
    - C18–C29: da GND ai pin 1 VREFR, 4 VDDL, 5 VSH2, 6 VREFL, 7 AVDDN, 15 VDD, 16 VSH3, 18 VSL2, 19 VSL3, 20 VSH1, 22 VSL1, 24 VCOM.
    - C30–C33: **"volanti"** tra 25–26, 27–28, 29–30, 31–32: obbligatori, se mancano lo schermo resta bianco o non si pulisce.
    - C34–C37: booster (ingresso, pompa, VGH, VGL), vedi sotto.
- **Booster** (spec fig. 9-2 = schema adattatore V1.0; i pin GDR/RESE pilotano un convertitore esterno):
  - `EPD_3V0` → C34 → GND; `EPD_3V0` → **L1** 10 µH → nodo `EPD_SW`.
  - **Q1** Si1304BDL (SC-70: G1 S2 D3): drain = `EPD_SW`, gate = GDR (pin 2) con **R17** 10 kΩ verso GND, source = RESE (pin 3) → **R9** 2,2 Ω 1 % → GND.
  - **D1** MBR0530: anodo `EPD_SW` → catodo VGH (pin 21); C36 VGH → GND.
  - Pompa negativa: C35 da `EPD_SW` a nodo `EPD_NP`; **D2** anodo `EPD_NP` → catodo GND; **D3** anodo VGL (pin 23) → catodo `EPD_NP`; C37 VGL → GND.
  - L1 = 10 µH come la spec p.10 (LCSC C18724392); la pagina prodotto diceva 47 µH NRH3010T470MN, scartato.
- ⚠ **Attenzione all'orientamento**: il pin 1 è VREFR/GDR/RESE (alta tensione). Se il FPC è saldato al contrario o specchiato, l'alta tensione finisce sui pin dell'MCU e lo schermo si rompe. Metti sul serigrafico "PIN 1" e il verso del FPC.
- **Firmware**: aspettare che BUSY torni alto, mai un ritardo fisso (a freddo il refresh è più lento). Con `EPD_3V0` spento, SCK/MOSI/CS/DC/RST vanno tenuti bassi: un pin alto alimenterebbe il pannello attraverso i suoi ingressi.

### 5.7 Sensori
- **U5** LIS2DW12 (LGA-12 2×2×0,7): VDD/VDD_IO = `3V0` + C12 100 nF + C13 1 µF; CS (pin 2) → `3V0` (modalità I2C); **SA0 (pin 3) → `3V0`** (indirizzo 0x19: il pull-up interno di SA0 non si disattiva, a GND assorbirebbe ≈ 120 µA); RES (pin 7) → GND; INT1 (pin 12) → `ACC_INT1`. R11, R12 10 kΩ pull-up su SDA/SCL.
- **Q3, Q4** ALS-PT19-315C/L177/TR8 (fronte e retro; pin 1 = collettore, segnato sul fondo; pin 2 = emettitore; pad 0,8×0,8 mm, interasse 1,5 mm; datasheet Everlight DLS-0000039 Rev. 8): collettore → `ALS_EN`, emettitore → AIN + R13/R14 47 kΩ → GND (⚠ taratura del valore), C14/C15 10 nF sugli ingressi ADC. Ogni faccia ha un foro/finestra nella scocca sopra il sensore.

### 5.8 Interfaccia utente
- **SW1–SW3** tasti tattili a GND con C 100 nF opzionale per antirimbalzo (DNP di default). **SW4** reset.
- **BZ1** piezo passivo (opzionale, DNP) tra `BUZZER_A` e `BUZZER_B` con R 100 Ω in serie: pilotato in controfase raddoppia l'ampiezza senza transistor.

### 5.9 Antenna NFC
- Spirale sul PCB (entrambi gli strati, nessun piano di massa sotto/attorno), ≈ 35 × 20 mm, 4–6 spire, L ≈ 1–2 µH.
- **C16, C17** C0G 0402 da NFC1 e NFC2 verso GND: con L = 1,5 µH partire da ~180 pF ciascuno, poi tarare a 13,56 MHz con VNA o prove col telefono (prevedi footprint per un secondo condensatore in parallelo).

---

## 6. BOM completa (v1, variante raccomandata)

Prezzi indicativi a 10 pezzi, USD. "Altezza" = sopra il PCB. Codici LCSC da cercare con l'MPN.

### 6.1 Componenti attivi e principali

| Rif. | Q.tà | Descrizione | MPN consigliato | Alternativa | Package / altezza | Prezzo ≈ |
|---|---|---|---|---|---|---|
| DS1 | 1 | E-paper 3,7" **Spectra 6** (6 colori), 480×720 verticale, JD7601, FPC 32p da saldare | osptek **EPD037A02** (vetro T037A02) | Good Display GDEY029F52 (4 colori, 2,9", vedi rev. 0) | 58×85,64×0,85 mm | ≈ 8 (¥58) |
| U1 | 1 | Modulo nRF52840 BLE+USB+NFC | Raytac **MDBT50Q-1MV2** | Ebyte E73-2G4M08S1C (più economico, 13×18 mm) | 10,5×15,5×2,05 mm | 9–11 |
| U2 | 1 | Caricatore LiPo lineare | Microchip **MCP73831T-2ACI/OT** | TI BQ25100 (DSBGA, più basso) | SOT-23-5, 1,1 mm | 0,5 |
| U3 | 1 | LDO 3,0 V 200 mA, Iq 25 nA | TI **TPS7A0230PDBVR** | TPS7A0230 X2SON (0,4 mm); XC6206P302MR (Iq 1 µA) | SOT-23-5, 1,1 mm | 0,5 |
| U4 | 1 | NOR flash QSPI 256 Mbit (32 MB) | Winbond **W25Q256JVEIQ** | W25Q128JVEIQ (16 MB) | WSON-8 8×6, ~0,75 mm | 2,5 |
| U5 | 1 | Accelerometro 3 assi ultra-low-power | ST **LIS2DW12TR** | ST LIS2DH12TR (più diffuso, 1,0 mm) | LGA-12 2×2×0,7 mm | 1,0 |
| U8 | 1 | ESD USB 2 linee (solo D+/D−) | TI **TPD2E2U06DRLR** | ST USBLC6-2P6 | SOT-5X3, 0,6 mm | 0,3 |
| Q1 | 1 | N-MOSFET booster display | Vishay **Si1304BDL-T1-GE3** (dalla BOM osptek) | — (quello del reference) | SC-70-3, ~1,0 mm | 0,3 |
| Q2 | 1 | P-MOSFET load switch display | Diodes **DMG2305UX-7** | AO3401A | SOT-23, 1,1 mm | 0,1 |
| Q3, Q4 | 2 | Fototransistor luce ambiente | Everlight **ALS-PT19-315C/L177/TR8** | Vishay TEMT6000X01 (più alto) | 1,7×0,8×0,6 mm | 0,2 cad. |
| D4 | 1 | TVS 5 V su VBUS | onsemi **ESD5Z5.0T1G** | — | SOD-523, 0,7 mm | ⚠ |
| D1–D3 | 3 | Schottky 30 V 0,5 A | onsemi **MBR0530T1G** | Nexperia PMEG3005EH (SOD-123F, 1,0 mm) | SOD-123, ~1,2 mm | 0,1 cad. |
| LED1 | 1 | LED rosso stato carica | qualsiasi 0402 rosso (es. Kingbright APHHS1005SURCK) | — | 0402 | 0,05 |
| Y1 | 1 | Quarzo 32,768 kHz, C_L 9 pF | Abracon **ABS07-32.768KHZ-9-T** | Epson FC-135 | 3,2×1,5×0,9 mm | 0,4 |

### 6.2 Elettromeccanici

| Rif. | Q.tà | Descrizione | MPN consigliato | Alternativa | Altezza | Prezzo ≈ |
|---|---|---|---|---|---|---|
| J1 | 1 | USB-C 16P **mid-mount** (in scasso nel PCB 0,8 mm) | GCT **USB4500-03-0-A** ⚠ (verifica geometria scasso) | equivalente LCSC "TYPE-C 16P sinking 0.8 mm" | ~0,8 mm sopra PCB ⚠ | 0,8 |
| J2 | — | 32 pad SMD passo 0,8 mm per saldare il FPC del display (nessun componente) | footprint da CAD/schema osptek | in alternativa il connettore 32P 0,8 mm usato sulla scheda adattatore osptek ⚠ | 0 mm | — |
| SW1–SW4 | 4 | Tasto tattile SMD ultrabasso, top push | **Panasonic EVPBB4A9E000** (2,6×1,6 mm, 2,4 N, 500 k cicli, rimbalzo max 10 ms; contatti A-A' e B-B' uniti a coppie; sotto il tasto nessuna pista né via: "no soldering area", datasheet ANCTB13E p.2) | EVPBB1AAE000 (1,0 N, 0,5 mm) se 2,4 N è troppo duro; C&K PTS530 / E-Switch TL3315 (4,5×4,5 mm). Il KMR221GLFS è alto 1,9 mm: scartato | 0,55 mm | ⚠ |
| BT1 | 1 | LiPo pouch 3,7 V ~100 mAh con PCM, linguette nichel | es. **102050** (1,0×20×50 mm) o **152040** | celle custom Grepow / AliExpress | 1,0–1,5 mm | 3–5 |
| BZ1 | 1 | *(opzionale, DNP)* trasduttore piezo SMD | Same Sky **CPT-9019S-SMT-TR** | — | 1,9 mm | 2,3 |
| JP1 | — | Ponticello a saldare chiuso per misura corrente batteria | KiCad `SolderJumper-2_P1.3mm_Bridged_RoundedPad1.0x1.5mm` (solo rame) | 2 test pad | 0 mm | — |
| TP1 | 1 | Footprint programmazione SWD | Tag-Connect **TC2030-NL** (solo pad, cavo a parte) | 5 pad test | 0 mm | — |

### 6.3 Passivi (tutti 0402 salvo indicazione; X5R/X7R per i ceramici, C0G per NFC e quarzo)

| Rif. | Q.tà | Valore | Uso |
|---|---|---|---|
| R1, R2 | 2 | 5,1 kΩ 1 % | CC1/CC2 USB-C |
| R3 | 1 | 20 kΩ 1 % | PROG caricatore (50 mA) |
| R4 | 1 | 1 kΩ | LED carica |
| R5, R6 | 2 | 10 MΩ 1 % | partitore batteria |
| R7 | 1 | 10 kΩ | pull-up CS# flash |
| R8 | 1 | 100 kΩ | pull-up `EPD_PWR_EN` (Q2 spento durante il reset) |
| R9 | 1 | 2,2 Ω 1 % (0603) | RESE booster (R2 nella BOM osptek) |
| R11, R12 | 2 | 10 kΩ | pull-up I2C |
| R13, R14 | 2 | 47 kΩ ⚠ | carico fototransistor |
| R16 | 1 | 100 Ω | serie buzzer (DNP) |
| R17 | 1 | 10 kΩ | gate Q1 verso GND (R12 nella spec osptek) |
| R18, R19 | 2 | 27 Ω | serie USB D+/D− (riferimento Raytac) |
| R20, R21 | 2 | 82 kΩ, 100 kΩ 1 % | partitore STAT → `CHG_STAT` |
| R22 | 1 | 47 kΩ | serie gate Q2 (avvio lento) |
| C1 | 1 | 10 µF 10 V (0603) | VBUS (riferimento Raytac) |
| C3 | 1 | 4,7 µF 10 V (0603) | uscita caricatore VBAT (minimo 4,7 µF da datasheet MCP73831; l'ingresso usa C1) |
| C4, C5 | 2 | 1 µF 10 V | LDO |
| C6 | 1 | 100 nF | filtro partitore batteria |
| C7 | 1 | 10 µF 6,3 V (0603) | bulk modulo |
| C8, C11, C12 | 3 | 100 nF | disaccoppiamento modulo, flash, accelerometro |
| C13 | 1 | 1 µF | accelerometro |
| C9, C10 | 2 | 12 pF C0G | quarzo 32 kHz (riferimento Raytac) |
| C14, C15 | 2 | 10 nF | ingressi ADC fototransistor |
| C16, C17 | 2 | 180 pF C0G ⚠ (+2 footprint DNP per taratura) | antenna NFC |
| C18–C37 | 20 | 1 µF 25 V X5R (0603) | display: C18–C29 disaccoppiamento, C30–C33 "volanti" pin 25–32, C34–C37 booster (= C1–C18, C21–C22 della BOM osptek) |
| C38 | 1 | 10 µF 6,3 V | bulk rail display `EPD_3V0` |
| C39–C41 | 3 | 100 nF (DNP) | antirimbalzo tasti |
| C42 | 1 | 10 nF X7R | gate→drain Q2 (avvio lento) |
| C43, C44 | 2 | C0G ⚠ valore da taratura (DNP) | secondo condensatore NFC1/NFC2 |
| AE1 | — | antenna NFC su PCB (solo rame, non in BOM) | §5.9 |
| L1 | 1 | 10 µH, cjiang **FTC201610S100MBCA** (LCSC C18724392, 0806 2,0×1,6×1,0 mm, 1 A, 580 mΩ) | booster display (spec T037A02 p.10) |

### 6.4 Meccanica e materiali non elettronici

| Voce | Q.tà | Note |
|---|---|---|
| PCB FR-4 2 strati 0,8 mm, ENIG, scasso USB-C + finestra display | 1 | ENIG per pad fini e contatti piatti |
| Biadesivo sottile (3M 9474LE o tesa 0,1 mm) | 1 | display e batteria |
| Kapton 0,05 mm | 1 | isolamento batteria/PCB e copertura retro |
| Scocca: 2 fogli PET/policarbonato 0,25 mm laminati, oppure stampa resina 0,6 mm | 1 | finestre per sensori luce e display |
| Cavo Tag-Connect TC2030-NL + programmatore SWD (J-Link EDU Mini o nRF52-DK usato come programmatore) | 1 | solo per primo flash del bootloader |

### 6.5 Variante B — se vuoi comunque la microSD

Aggiungi: **J3** slot microSD push-push basso (Molex 5033981892, 1,28 mm) · **Q5** P-MOSFET DMG2305UX per tagliare l'alimentazione della SD · R 100 kΩ gate · 4× R 47 kΩ pull-up (CMD, DAT0–DAT3) · C 10 µF + 100 nF sull'alimentazione SD · 4 pin SPI in più (puoi condividere SCK/MOSI con il display, CS separato, MISO dedicato). Puoi tenere anche la flash: la SD diventa solo "importazione" e le foto vengono copiate in flash.

### 6.6 Costo stimato per unità (10 pezzi)

| Blocco | ≈ USD |
|---|---|
| Display EPD037A02 | 8 |
| Modulo nRF52840 | 10 |
| Altri attivi (flash 32 MB inclusa) | 8 |
| Passivi + connettori + tasti | 4 |
| Batteria | 4 |
| PCB + assemblaggio (JLCPCB, 0,8 mm, un lato) | 6–10 |
| **Totale** | **≈ 40–45** |

---

## 7. Logica del firmware (macchina a stati)

```
SLEEP (System ON, RTC + accelerometro attivi, ~4 µA)
  │ interrupt accelerometro / tasto / campo NFC
  ▼
CHECK_LIGHT ── buio su entrambe le facce ──► SLEEP
  │ luce su almeno una faccia per > 3 s
  ▼
READING (timer avviato, foto successiva disegnata: refresh 15–30 s ⚠)
  │ controllo luce ogni 10 s; nessun movimento per 20 min → pausa
  │ buio su entrambe le facce per > 5 s
  ▼
CLOSING (salva sessione in flash, disegna foto + striscia statistiche)
  ▼
SLEEP
```
Tasti ignorati quando entrambe le facce sono al buio (libro chiuso).
Se il libro non viene aperto per 24 h, l'RTC fa un refresh completo della stessa immagine (raccomandazione del produttore del display).
Non usare il segnalibro sotto 0 °C o sopra 35–40 °C (es. in macchina d'estate): la qualità del display non è garantita.

---

## 8. Prossimi passi

1. Comprare il modulo osptek EPD037A02 (schermo + adattatore) e la base di test ESP32-S3 per vederlo funzionare subito con l'esempio; poi collegare l'adattatore a una XIAO nRF52840 Plus e portare il driver JD7601. Misurare tempo di refresh e consumo reale (non dichiarati).
2. Confermare sui datasheet tutte le voci ⚠ (piedinatura FPC, booster, altezze connettori).
3. Disegnare lo schema in KiCad seguendo la §5, poi il contorno meccanico 65×146 mm (§2, rev. 8).
4. Ordinare la v1 su JLCPCB (FR-4 0,8 mm, assemblaggio economico su un lato).

### Fonti consultate
- Tempo di refresh GDEY029F51 / F52 / F51H: [buyepaper.com GDEY029F51](https://buyepaper.com/products/gdey029f51), [buyepaper.com GDEY029F52](https://buyepaper.com/products/gdey029f52), [buyepaper.com GDEY029F51H](https://buyepaper.com/products/gdey029f51h)
- Schema di riferimento booster DESPI-C02: [DESPI-C02 SCH V1.0](https://aws.robu.in/wp-content/uploads/2023/06/DESPI-C02_SCH-V1.025e8.pdf), [manuale DESPI-C02](https://cdn.ozdisan.com/ETicaret_Dosya/1564118_1018435547..pdf), [Waveshare 2.66" schematic](https://files.waveshare.com/upload/6/67/2.66inch_e-Paper_Schematic.pdf)
- Modulo MDBT50Q-1MV2: [datasheet Raytac Ver. K](https://cdn.sparkfun.com/assets/4/7/4/3/8/_nRF52840__MDBT50Q-1MV2___MDBT50Q-P1MV2_Ver.K_spec.pdf), [DigiKey](https://www.digikey.com/en/products/detail/raytac/MDBT50Q-1MV2/13677591)
