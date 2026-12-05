# Segnafoto — lista acquisti per il prototipo

> 2026-12-02 · Prezzi e disponibilità da ricontrollare sul sito al momento dell'ordine (cambiano spesso).
> Legenda riuso: **✅ PCB** = lo stesso pezzo va anche sulla PCB finale · **🔁 stesso chip** = breakout con lo stesso chip della PCB (firmware e driver identici) · **🧪 solo prototipo**.

## A. Prototipo su breadboard (da comprare subito)

| # | Q.tà | Componente | Riuso | Dove comprarlo | Prezzo ≈ |
|---|---|---|---|---|---|
| 1 | 1 | **osptek EPD037A02, variante "模组" (schermo + adattatore)**: 3,7" Spectra 6, 480×720, adattatore con pin 2,54 mm (3V3/GND/SDA/SCL/CS/DC/RST/BUSY) e booster già montato | ✅ PCB (schermo) · 🧪 adattatore (il suo schema JLC EDA è quello da copiare) | Taobao, negozio osptek 鱼鹰光电 (l'annuncio che hai trovato) | ¥78 |
| 2 | 2 | **osptek EPD037A02, variante "单屏" (solo schermo)**: uno di scorta per il prototipo, uno per la prima PCB | ✅ PCB | stesso negozio | ¥58 cad. |
| 2b | 1 | **Base di test ESP32-S3 osptek** con l'esempio già caricato: si collega all'adattatore e mostra subito un'immagine, per verificare lo schermo prima di scrivere il driver per nRF52840 | 🧪 | stesso negozio | ¥35 |
| 3 | 1 | **Seeed XIAO nRF52840 Plus** — stesso chip nRF52840 della PCB, 20 GPIO, caricatore LiPo e flash QSPI 2 MB già a bordo, USB-C | 🔁 stesso chip | [Seeed Studio](https://www.seeedstudio.com/Seeed-Studio-XIAO-nRF52840-Plus-p-6359.html) · [The Pi Hut](https://thepihut.com/collections/adafruit-development-boards/products/seeed-xiao-nrf52840-plus) · [OpenELab](https://openelab.io/products/seeed-studio-xiao-nrf52840-plus) | ~10 $ |
| 4 | 1 | **Accelerometro LIS2DW12** breakout (DFRobot Fermion SEN0405) | 🔁 stesso chip | [DFRobot](https://dfrobot.com/product-2337.html) · [Mouser](https://www.mouser.com/c/?q=SEN0405) · [Farnell](https://uk.farnell.com/dfrobot/sen0405/triple-axis-accelerometer-sensor/dp/3879715) | ~4 $ |
| 5 | 2 | **Sensore luce ALS-PT19** breakout (Adafruit 2748) — uno per faccia | 🔁 stesso chip | [Adafruit](https://www.adafruit.com/products/2748) · [BerryBase (DE)](https://www.berrybase.de/en/adafruit-als-pt19-analogue-light-sensor-breakout) · [Melopero (IT)](https://www.melopero.com/en/shop/sensors/light-and-color/adafruitalspt19analoglightsensorbreakout/) | ~2,5 $ cad. |
| 6 | 1 | **Antenna NFC flessibile 13,56 MHz** con terminali saldabili, da collegare ai pad NFC1/NFC2 (P0.09/P0.10) sul retro della XIAO | 🧪 (sulla PCB l'antenna è disegnata in rame) | [Taoglas FXR.2525 (RS)](https://uk.rs-online.com/web/p/rfid-antennas/0690942) · guida collegamento: [Seeed wiki NFC](https://wiki.seeedstudio.com/XIAO-BLE-Sense-NFC-Usage/) | 3–6 $ |
| 7 | 1 | **LiPo 3,7 V ~100 mAh** sottile con protezione (PCM), es. formato 102050 o 402030 | ✅ PCB (se scegli già il formato finale) | [AliExpress "102050 lipo"](https://www.aliexpress.com/w/wholesale-102050-lipo.html) · alternativa Adafruit: [350 mAh](https://www.adafruit.com/products/2750) (più spessa, va bene per il banco) | 3–7 $ |
| 8 | 1 | Kit tasti tattili 6×6 mm da breadboard + breadboard + cavetti jumper | 🧪 | qualsiasi negozio (Amazon, AliExpress) | 5–8 $ |
| 9 | 1 | *(opzionale)* piezo passivo da breadboard per provare l'avviso pausa | 🧪 | qualsiasi negozio | 1 $ |
| 10 | 4 | Condensatori C0G 100–220 pF (assortimento) per tarare l'antenna NFC | 🧪 | assortimento 0805/through-hole | 3 $ |

**Totale prototipo ≈ 70–80 $** (spedizioni escluse; il display ora costa ¥229 per 3 schermi + adattatore + base di test).

### Note sul prototipo
- **Flash**: i 2 MB della XIAO bastano solo per **≈ 11 foto** da 172,8 KB (480×720): va bene per i primi test. Per provarne di più aggiungi un breakout W25Q128 (16 MB): [Adafruit SPI Flash W25Q128 (Pimoroni)](https://shop.pimoroni.com/en-us/products/adafruit-spi-flash-breakout-w25q128-128-mbit-16-mbyte).
- **Documentazione da scaricare subito dal negozio**: GitHub `display-epd-3.7inch-480x720`, specifica T037A02, schema JLC EDA dell'adattatore, esempio `esp32s3-jd7601-spi`. Il gruppo QQ di supporto è indicato nella scheda prodotto.
- **Caricatore**: la XIAO ha già il suo (BQ25101); la batteria si salda ai pad BAT+/BAT− sul retro.
- **Orientamento del FPC**: il pin 1 è alta tensione (VREFR/GDR/RESE). Se colleghi il cavo al contrario lo schermo si rompe: usa l'adattatore osptek per il prototipo.
- **Pin della XIAO Plus**: display 6 (SCK, MOSI, CS, DC, RST, BUSY) + I2C 2 + interrupt accelerometro 1 + 2 sensori luce + 3 tasti = 14 pin, ci stai. Con la XIAO normale (11 pin) non basterebbero.
- **Programmazione**: la XIAO si programma via USB (Arduino, CircuitPython o Zephyr), non serve un programmatore SWD per il prototipo.

---

## B. Componenti per la PCB da comprare insieme (così li provi prima)

Questi sono i pezzi esatti della BOM v1. Comprarne qualcuno ora serve a controllare dimensioni e altezze con il calibro prima di disegnare il PCB. Se fai assemblare il PCB da JLCPCB, la maggior parte la prenderanno loro da LCSC: qui basta 1–2 pezzi dei componenti meccanici.

| Componente | MPN | Perché comprarlo ora | LCSC | DigiKey | Mouser |
|---|---|---|---|---|---|
| Modulo nRF52840 | MDBT50Q-1MV2 | verificare spessore reale (2,05 o 2,2 mm) | [cerca](https://www.lcsc.com/search?q=MDBT50Q-1MV2) | [scheda](https://www.digikey.com/en/products/detail/raytac/MDBT50Q-1MV2/13677591) | [cerca](https://www.mouser.com/c/?q=MDBT50Q-1MV2) |
| Induttore booster display | NRH3010T470MN (47 µH) | (lo monta JLCPCB) | [cerca](https://www.lcsc.com/search?q=NRH3010T470MN) | [cerca](https://www.digikey.com/en/products/result?keywords=NRH3010T470MN) | [cerca](https://www.mouser.com/c/?q=NRH3010T470MN) |
| USB-C mid-mount | USB4500-03-0-A | misurare lo scasso nel PCB | [cerca](https://www.lcsc.com/search?q=USB4500-03-0-A) | [cerca](https://www.digikey.com/en/products/result?keywords=USB4500-03-0-A) | [cerca](https://www.mouser.com/c/?q=USB4500-03-0-A) |
| Tasto tattile basso | KMR221GLFS | provare la sensazione e l'altezza | [cerca](https://www.lcsc.com/search?q=KMR221GLFS) | [cerca](https://www.digikey.com/en/products/result?keywords=KMR221GLFS) | [cerca](https://www.mouser.com/c/?q=KMR221GLFS) |
| Caricatore LiPo | MCP73831T-2ACI/OT | (lo monta JLCPCB) | [cerca](https://www.lcsc.com/search?q=MCP73831T-2ACI%2FOT) | [cerca](https://www.digikey.com/en/products/result?keywords=MCP73831T-2ACI%2FOT) | [cerca](https://www.mouser.com/c/?q=MCP73831T-2ACI%2FOT) |
| LDO 3,0 V | TPS7A0230PDBVR | (lo monta JLCPCB) | [cerca](https://www.lcsc.com/search?q=TPS7A0230PDBVR) | [cerca](https://www.digikey.com/en/products/result?keywords=TPS7A0230PDBVR) | [cerca](https://www.mouser.com/c/?q=TPS7A0230PDBVR) |
| Flash QSPI 32 MB | W25Q256JVEIQ | (la monta JLCPCB) | [cerca](https://www.lcsc.com/search?q=W25Q256JVEIQ) | [cerca](https://www.digikey.com/en/products/result?keywords=W25Q256JVEIQ) | [cerca](https://www.mouser.com/c/?q=W25Q256JVEIQ) |
| Accelerometro | LIS2DW12TR | (lo monta JLCPCB) | [cerca](https://www.lcsc.com/search?q=LIS2DW12TR) | [cerca](https://www.digikey.com/en/products/result?keywords=LIS2DW12TR) | [cerca](https://www.mouser.com/c/?q=LIS2DW12TR) |
| Fototransistor | ALS-PT19-315C/L177/TR8 | (lo monta JLCPCB) | [cerca](https://www.lcsc.com/search?q=ALS-PT19-315C) | [cerca](https://www.digikey.com/en/products/result?keywords=ALS-PT19-315C) | [cerca](https://www.mouser.com/c/?q=ALS-PT19-315C) |
| MOSFET booster | Si1304BDL-T1-GE3 | (lo monta JLCPCB) | [cerca](https://www.lcsc.com/search?q=SI1304BDL) | [cerca](https://www.digikey.com/en/products/result?keywords=SI1304BDL-T1-GE3) | [cerca](https://www.mouser.com/c/?q=SI1304BDL-T1-GE3) |
| Schottky | MBR0530T1G | (lo monta JLCPCB) | [cerca](https://www.lcsc.com/search?q=MBR0530T1G) | [cerca](https://www.digikey.com/en/products/result?keywords=MBR0530T1G) | [cerca](https://www.mouser.com/c/?q=MBR0530T1G) |
| ESD USB | TPD2E2U06DRLR | (lo monta JLCPCB) | [cerca](https://www.lcsc.com/search?q=TPD2E2U06DRLR) | [cerca](https://www.digikey.com/en/products/result?keywords=TPD2E2U06DRLR) | [cerca](https://www.mouser.com/c/?q=TPD2E2U06DRLR) |
| Quarzo 32,768 kHz | ABS07-32.768KHZ-9-T | (lo monta JLCPCB) | [cerca](https://www.lcsc.com/search?q=ABS07-32.768KHZ) | [cerca](https://www.digikey.com/en/products/result?keywords=ABS07-32.768KHZ-9-T) | [cerca](https://www.mouser.com/c/?q=ABS07-32.768KHZ-9-T) |
| Piezo SMD (opzionale) | CPT-9019S-SMT-TR | sentire il volume reale prima di decidere | [cerca](https://www.lcsc.com/search?q=CPT-9019S-SMT-TR) | [cerca](https://www.digikey.com/en/products/result?keywords=CPT-9019S-SMT-TR) | [cerca](https://www.mouser.com/c/?q=CPT-9019S-SMT-TR) |
| Cavo SWD per la PCB | TC2030-NL (+ programmatore J-Link EDU Mini o una nRF52-DK) | serve solo per il primo bootloader sulla PCB | — | [cerca](https://www.digikey.com/en/products/result?keywords=TC2030-NL) | [cerca](https://www.mouser.com/c/?q=TC2030-NL) |

I link "cerca" aprono la ricerca per codice: controlla che il codice trovato corrisponda esattamente e che ci sia stock.

### Fonti consultate
Display attuale: scheda prodotto osptek EPD037A02 (Taobao, negozio 鱼鹰光电) · GitHub `display-epd-3.7inch-480x720` · specifica T037A02 · schema JLC EDA della scheda adattatore.
Display scartato (rev. 0), solo per confronto: [Good Display GDEY029F52](https://www.good-display.com/product/742.html) · [buyepaper GDEY029F52](https://buyepaper.com/products/gdey029f52) · [buyepaper DESPI-C02](https://buyepaper.com/products/development-kit-connection-adapter-board-for-eaper-display-demo-kit) · [OpenELab DESPI-C02](https://openelab.io/products/24-pin-serial-e-paper-screen-hat-adapter-board) · [CNX Software, XIAO Plus](https://www.cnx-software.com/2025/01/13/seeed-studio-xiao-plus-series-adds-more-gpio-castellated-holes/) · [DFRobot SEN0405](https://dfrobot.com/product-2337.html) · [Adafruit 2748](https://www.adafruit.com/products/2748) · [Seeed wiki NFC](https://wiki.seeedstudio.com/XIAO-BLE-Sense-NFC-Usage/) · [DigiKey MDBT50Q-1MV2](https://www.digikey.com/en/products/detail/raytac/MDBT50Q-1MV2/13677591)
