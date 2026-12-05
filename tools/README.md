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
