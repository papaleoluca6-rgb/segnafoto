# tools - convertitore foto

`converti_foto.py` trasforma foto (JPG, PNG, …) nel formato `.sf6` del Segnafoto: 480×720 verticale,
6 colori Spectra 6, 4 bit per pixel, 172 816 byte (formato definito nel protocollo firmware ↔ tool, §1).

## Installazione
```
python -m pip install -r tools/requirements.txt
```

## Uso
```
python tools/converti_foto.py foto.jpg                      # -> sf6/foto.sf6
python tools/converti_foto.py cartella/ -o uscita/ --anteprima
python tools/converti_foto.py cartella/ --usb E: --album vacanze   # copia in E:/FOTO/vacanze/
```
Opzioni:
- `--adatta`: foto intera con bande bianche (default: riempie 480×720 ritagliando al centro)
- `--saturazione 1.3`, `--contrasto 1.1`: 1.0 = invariato. I valori predefiniti sono `SATURAZIONE_PREDEFINITA` e
  `CONTRASTO_PREDEFINITO` in `palette.py` (oggi 1.0, da regolare dopo la prova sul pannello, P-03): valgono anche per
  gli slider della pagina web, dopo `python tools/palette.py --js`
- `--curva-s 0.5` (0..1, 0 = nessuna) e `--gamma-mezzitoni 0.85` (< 1 schiarisce i mezzitoni): curva dei toni
  dopo saturazione e contrasto. Predefiniti `CURVA_S_PREDEFINITA` e `GAMMA_MEZZITONI_PREDEFINITO` in `palette.py`
  (oggi neutri, da regolare con P-03); la pagina web usa la curva predefinita (tabella `TONE_LUT` in `palette.js`)
- `--no-serpentina`: Floyd–Steinberg classico (default: serpentina, meno "scie")
- `--bloccata`: imposta il flag "foto bloccata" nell'header
- `--anteprima`: salva anche `<nome>_anteprima.png` con i 6 colori della palette
- `--usb <unità>` e `--album <nome>`: copia i file in `<unità>/FOTO/<album>/` (senza `--album` direttamente in `FOTO/`)

I nomi dei file diventano solo ASCII (`Città al mare.jpg` → `Citt_al_mare.sf6`).
La rotazione EXIF (foto del telefono girate) è applicata in automatico.

## Preparare un album
`prepara_album.py` prende una cartella con tante foto (anche 100+, anche con sottocartelle) e prepara tutto per la
chiavetta, scegliendo da solo per ogni foto inquadratura, contrasto, saturazione e nitidezza. Il dithering e il
formato `.sf6` sono quelli di `converti_foto.py` (stesse funzioni, importate).
```
python tools/prepara_album.py foto_vacanze/ -o pronto/
python tools/prepara_album.py foto_vacanze/ --capacita xiao --usb E:
```
Nella cartella di uscita (default `album_sf6/`):
- `FOTO/` pronta da copiare sulla chiavetta: un file `0001_<nome>.sf6` per foto, nomi solo ASCII
  (`Città al mare.jpg` → `0002_Citta_al_mare.sf6`), numerati nell'ordine scelto (il segnalibro mostra in ordine
  alfabetico, quindi il numero decide l'ordine). Le sottocartelle di primo livello dell'ingresso diventano album
  (`FOTO/Mare_2024/`; le sottocartelle più profonde finiscono nel loro album di primo livello); `--album nome` mette
  tutto in un solo album.
- `provino.html`: per ogni foto l'originale (riquadro giallo = ritaglio, azzurro = volti trovati) accanto
  all'anteprima a 6 colori, con i parametri scelti. Spunta le foto venute male: la casella in alto elenca i file da
  cancellare da `FOTO/`. In fondo le foto non incluse e perché. ⚠ L'anteprima usa la palette teorica finché P-02/P-03
  non danno i colori veri del pannello.
- `album.csv` (separatore `;`, si apre con Excel): nome, data, parametri ed esito di ogni file
  (`ok`, `duplicato`, `saltata`, `errore`, `esclusa`).

Opzioni principali:
- `--ordine data|nome|casuale`: data di scatto EXIF (default; senza EXIF la data del file), nome del file, oppure
  casuale ma ripetibile (`--seme 1`).
- `--capacita xiao|pcb|<MB>`: controlla che le foto ci stiano (XIAO 2 MB ≈ 11 foto, PCB 32 MB ≈ 190). Se sono
  troppe chiede quante tenerne (le prime nell'ordine scelto); senza terminale si ferma e suggerisce `--max N`.
  `--max N` tiene le prime N. Con `--usb` e senza `--capacita` il limite è lo spazio libero dell'unità.
  ⚠ Il calcolo assume cluster da 4 KB (172 816 byte → 176 128 su disco) e 64 KB per FAT, cartella radice e
  `STATS.CSV`: da verificare sul volume formattato dal firmware (Proprietà dell'unità in Windows).
- `--usb E:` copia `FOTO/` sull'unità; avvisa se lì ci sono già altri `.sf6` (restano e si mescolano).
- `--processi N`: processi in parallelo (default: tutti i core logici). `--sovrascrivi` rifà un'uscita esistente.
- Formati: JPG, PNG, WEBP (e BMP, GIF, TIFF come `converti_foto.py`); HEIC dell'iPhone solo con `pillow-heif`
  installato, altrimenti saltati con un avviso. Rotazione EXIF applicata. I duplicati esatti (stesso contenuto,
  hash SHA-256) sono scartati, tenendo il primo in ordine di percorso.

### Cosa sceglie l'automatico (deterministico: stessa foto → stesso file)
I valori da regolare sono nel blocco `AUTO_*` di `palette.py` (⚠ da regolare dopo P-03). Da riga di comando
(`python tools/prepara_album.py -h`) si forzano inquadratura, soglia delle bande, percentili, stiramento massimo, soglia notte,
saturazione (fissa o limiti min/max), contrasto, curva dei toni e forza della nitidezza; gli altri `AUTO_*`
(margine dei volti, peso del centro, tolleranza 2:3, soglie di saturazione media, raggio e soglia della nitidezza)
si cambiano solo in `palette.py`. Fissi nel codice, non da regolare sul pannello: rilevatore volti (immagine ridotta
a 800 px, parametri standard di OpenCV), mappa di salienza (160 px, sfumatura 3 %), aria sopra i volti (30 % dello
spazio libero).
1. **Inquadratura** 480×720 verticale. Se la foto è già 2:3 (±3 %) la riempie e basta. Altrimenti:
   - con `opencv-python` 4.x installato cerca i volti (rilevatore Haar di OpenCV): il ritaglio li tiene centrati
     (in orizzontale) o nella parte alta con un po' d'aria sopra (in verticale);
   - senza volti (o senza OpenCV) usa una **mappa di salienza**: dettaglio locale (gradienti di luminosità) più
     colori "rari" rispetto alla media della foto, sfumata; il ritaglio è la finestra 2:3 che ne contiene di più,
     con una leggera preferenza per il centro (`AUTO_PESO_CENTRO`).
   - **Sempre pieno** (scelta di Luca): l'automatico riempie sempre 480×720, anche panorami e gruppi di volti più
     larghi del ritaglio (in quel caso il ritaglio sta al centro dei volti). Le bande bianche si ottengono solo con
     `--inquadratura adatta` (tutte le foto) o con `--soglia-adatta 0.6`: la foto va in adatta se il miglior
     ritaglio tiene meno di quella quota della salienza (o dei volti). Default `AUTO_SOGLIA_ADATTA = 0`.
2. **Contrasto**: stiramento lineare della luminosità tra lo 0,5° e il 99,5° percentile (le bande escluse), con
   guadagno massimo ×1,6 così le foto nebbiose non diventano rumore. **Le foto notturne non si toccano**: se la
   luminosità mediana è sotto 60 su 255 (`AUTO_SOGLIA_NOTTE`, `--soglia-notte`) niente stiramento, così restano
   scure (nel CSV: `livelli ... (notturna)`). Poi contrasto e curva dei toni dei valori
   predefiniti (`CONTRASTO_PREDEFINITO`, `CURVA_S_PREDEFINITA`, `GAMMA_MEZZITONI_PREDEFINITO`).
3. **Saturazione** in funzione della saturazione media della foto: ≤ 0,15 (foto spenta) → ×1,6, ≥ 0,50 (già
   satura) → ×1,0, lineare in mezzo (`AUTO_SATURAZIONE_MIN/MAX`, `AUTO_SAT_MEDIA_BASSA/ALTA`). `--saturazione 1.2`
   la fissa per tutte.
4. **Nitidezza**: maschera di contrasto leggera (raggio 1 px, 60 %, soglia 2) sull'immagine 480×720, prima del
   dithering. `--nitidezza 0` la toglie.

Tempi misurati (portatile i5-1135G7, 4 core / 8 thread, 8 processi): 101 immagini sintetiche fino a 2400 px in
80 s; foto da 12 MP (4032×3024) 1,2 s l'una, cioè circa 2 minuti per 100 foto. Quasi tutto il tempo è il
dithering in Python puro, identico a quello della pagina web.

## Palette
Colori e indici stanno **solo** in `palette.py` (indici ⚠ del protocollo, da confermare col codice osptek).
Il file `.sf6` contiene solo l'indice; l'RGB di ogni inchiostro è il colore **come appare sul pannello** (con la carta
bianca = 255,255,255) e serve al dithering e all'anteprima. Il dithering comprime la foto tra il nero e il bianco
del pannello (il bianco di un pannello Spectra 6 è un grigio chiaro), così l'errore si distribuisce solo su ciò che il
pannello sa mostrare. Oggi i valori sono nominali (⚠ P-02): con questi la compressione non cambia nulla.

### Misurare i colori del pannello (P-02)
```
python tools/bersaglio.py --crea -o bersagli/
```
Copia `bersaglio_pieni.sf6` e `bersaglio_trame.sf6` in `FOTO/` della chiavetta e mostrali sul segnalibro.
Il primo ha i 6 inchiostri a blocchi pieni (2 colonne × 3 righe: nero, bianco / giallo, rosso / blu, verde), il
secondo gli stessi blocchi a scacchiera di 1 pixel con il bianco, per vedere quanto sbiadisce un colore a punti isolati.
1. Fotografa il pannello con luce del giorno uniforme, senza flash, con un foglio di carta bianca accanto.
2. Ritaglia la foto esattamente sull'area attiva del pannello.
3. Leggi il colore del foglio nella foto (contagocce di un qualsiasi editor) e lancia:
```
python tools/bersaglio.py --misura foto_ritagliata.jpg --carta 231,229,224
```
Stampa le righe di `PALETTE` (mediana del centro di ogni blocco, bilanciata sul foglio) da copiare in `palette.py`;
poi `python tools/palette.py --js` e annota la misura in `docs/misure.md`. Una fotocamera dà valori approssimati:
un colorimetro sarebbe più preciso.

Dopo una modifica rigenera la copia per la pagina web:
```
python tools/palette.py --js
```
Il test `test_web_palette_in_sync` fallisce se ci si dimentica.

## Test
```
python -m pytest tools/
```
Con Node.js installato, `test_js_dither_matches_python` controlla che `web/dither.js` produca **gli stessi byte**
di questo script a partire dalla stessa immagine 480×720 (dithering in interi, nessuna differenza di arrotondamento);
`test_js_tone_and_measured_palette_match_python` fa lo stesso con una curva dei toni attiva e una palette misurata
d'esempio (di un altro pannello, solo per il test).
Il file completo da una foto può invece differire di poco tra pagina e script: il ridimensionamento lo fa
il browser (canvas) da una parte e Pillow (Lanczos) dall'altra.
