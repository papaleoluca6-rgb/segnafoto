# web - pagina del telefono

Pagina statica (HTML/CSS/JS, niente build) che:
1. prende una foto (galleria o fotocamera) e la fa ritagliare in 480×720: trascina per spostare,
   pizzica o cursore per lo zoom, "Adatta" per la foto intera con bande bianche, "Ruota ↻";
2. fa il dithering a 6 colori in un Web Worker (stesso algoritmo e stessa palette di `tools/converti_foto.py`);
   "Anteprima 6 colori" mostra il risultato come apparirà sul segnalibro;
3. invia la foto al segnalibro via Bluetooth, oppure "Scarica .sf6" per copiarla a mano nella cartella `FOTO/` della chiavetta;
4. alla connessione imposta l'ora del segnalibro, mostra le statistiche di lettura e permette di impostare il libro;
5. sezione Lettura (idee prese da Bookly, Bookmory, Goodreads, StoryGraph):
   - avanzamento del libro in %, **ritmo** in pagine/ora e **tempo stimato per finire** (anche in giorni, al ritmo
     dell'obiettivo); il ritmo compare dopo 10 minuti di lettura, quando aggiorni "Pagina a cui sei arrivata";
   - **obiettivo giornaliero** in minuti, con barretta sotto "Oggi";
   - **Finito / Abbandonato** con voto 1–5, **storico dei libri** ed **export CSV** nel formato di Goodreads,
     che si importa in Goodreads e in StoryGraph.
   Autore, obiettivo e storico restano nel browser (`localStorage`): ogni telefono ha il suo.

File: `index.html`, `style.css`, `app.js` (interfaccia), `dither.js` + `worker.js` (conversione),
`ble.js` (protocollo Bluetooth), `lettura.js` (ritmo, stime, storico, CSV), `sim.js` (simulatore), `palette.js` (generato da `tools/palette.py --js`, non modificarlo a mano).

## Provarla sul PC senza segnalibro
```
python -m http.server 8765 --bind 127.0.0.1 --directory web
```
Apri <http://127.0.0.1:8765/?sim=1>: un segnalibro finto risponde a tutti i comandi e controlla il CRC.
Varianti: `?sim=1&mtu=23` (MTU minimo, blocchi piccoli), `?sim=1&bluefy=1` (come Bluefy: niente scrittura senza risposta),
`?sim=1&vecchio=1` (firmware senza la dimensione dei blocchi nella risposta a BEGIN).
Il simulatore ha una coda di ricezione di 17 KB come il firmware: se la pagina inviasse troppo avanti, i pacchetti si perderebbero.
Il registro in fondo alla pagina mostra cosa succede.

Senza `?sim=1` su `localhost` funziona col segnalibro vero (Chrome o Edge su PC con Bluetooth).

## Telefono
- **Android**: Chrome.
- **iPhone**: Safari **non** ha il Bluetooth per le pagine web (Apple non lo prevede). Due strade:
  1. **Estensione Safari "ioswebble" (beacio)**, iOS 26 o successivo: aggiunge `navigator.bluetooth` a Safari,
     quindi la pagina funziona così com'è e il tag NFC apre direttamente la pagina giusta. Attivarla in
     Impostazioni → App → Safari → Estensioni con "Consenti su tutti i siti web" (non in Navigazione privata).
     ⚠ Non ancora provata su un iPhone.
  2. **Bluefy** (app gratuita): il tag apre Safari, la pagina mostra "Copia indirizzo" da incollare in Bluefy
     (poi basta un preferito). Bluefy accetta uno schema di link per aprire una pagina direttamente, ma la sintassi
     non è documentata: quando si conosce, impostare `BLUEFY_OPEN` in `app.js` e comparirà il pulsante "Apri in Bluefy".
  La pagina mostra queste istruzioni da sola quando il Bluetooth manca su iPhone.
- Il Bluetooth funziona solo da `https://` (o `localhost`): GitHub Pages va bene.

## Pubblicazione su GitHub Pages
GitHub Pages da branch pubblica solo la radice del repo o `docs/`; per pubblicare `web/` serve una GitHub Action.
1. Repo su GitHub (Pages gratis solo per repo pubblici).
2. Settings → Pages → Source: **GitHub Actions**.
3. File `.github/workflows/pages.yml`:
```yaml
name: pages
on:
  push:
    branches: [main]
    paths: ["web/**"]
  workflow_dispatch:
permissions:
  contents: read
  pages: write
  id-token: write
jobs:
  deploy:
    runs-on: ubuntu-latest
    environment: github-pages
    steps:
      - uses: actions/checkout@v4
      - uses: actions/upload-pages-artifact@v3
        with:
          path: web
      - uses: actions/deploy-pages@v4
```
L'indirizzo sarà `https://<utente>.github.io/<nome-repo>/`: è quello da scrivere nel tag NFC.

## Note
- Saturazione e contrasto partono da `SATURAZIONE_PREDEFINITA` e `CONTRASTO_PREDEFINITO` di `tools/palette.py`
  (oggi 1.0, da regolare dopo la prova sul pannello, P-03); cambiali lì e rigenera `palette.js` con `python tools/palette.py --js`.
  Lo stesso vale per la curva dei toni (`CURVA_S_PREDEFINITA`, `GAMMA_MEZZITONI_PREDEFINITO`), che la pagina applica
  senza slider, e per i colori degli inchiostri: quando saranno quelli misurati sul pannello (P-02, vedi `tools/README.md`)
  l'anteprima "6 colori" mostrerà la foto come apparirà davvero.
- Libro: "Pagina a cui sei arrivata" viene precompilata dal segnalibro (GET_BOOK) alla connessione.
- Il segnalibro manda l'UUID del servizio nell'advertising e il nome `Segnafoto-XXXX` nella scan response
  (insieme non stanno in 31 byte); la pagina filtra per nome e dichiara il servizio in `optionalServices`.
- Dimensione dei blocchi: la indica il segnalibro nella risposta a BEGIN. Con un firmware che non la manda la pagina
  prova 240 byte e scende (178, 120, 60, 16) se la scrittura viene rifiutata o se il CRC finale è errato.
- Controllo di flusso: la pagina non manda mai più di 16 KB oltre l'ultima conferma 0x90; il pacchetto che toccherebbe
  il limite viene accorciato per finire esattamente sul confine dei 16 KB (altrimenti la conferma non arriverebbe mai).
- Album: 0 = cartella `FOTO/`, 1 = prima sottocartella in ordine alfabetico, e così via.

## Installare come app
La pagina è un'app installabile (`manifest.webmanifest` + `sw.js`). Android: Chrome → menu ⋮ → **Installa app**
(o "Aggiungi a schermata Home"): si apre a schermo intero con la sua icona e si avvia anche senza rete
(il Bluetooth funziona offline). Online usa sempre l'ultima versione pubblicata. Se cambi l'elenco dei file
in `sw.js`, aumenta `VERSION`.
