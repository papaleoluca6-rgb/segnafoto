# Guida: sbroglio automatico con Freerouting e KiCad (procedura manuale)

Procedura completa, passo per passo, per sbrogliare la scheda Segnafoto con **Freerouting** partendo da **KiCad 10**
(installato in `C:\Program Files\KiCad\10.0`). Tutto a mano: Freerouting è un autorouter classico (algoritmo a
costi e passate di rip-up) e non serve nessun servizio online.

Flusso in breve:

```
KiCad (piazzamento + regole) ──Esporta DSN──► Freerouting (sbroglio) ──Esporta SES──► KiCad (importa, DRC, zone)
```

> Le voci di menu di Freerouting cambiano un po' tra versioni: se un nome non coincide, cerca la voce equivalente
> nello stesso menu.

---

## 0. Cosa serve (una volta sola)

1. **Freerouting** – scaricalo dalla pagina *Releases* del repository `freerouting/freerouting` su GitHub.
   - Consigliato su Windows: l'**installer `.msi`**, che include già il suo runtime Java.
   - In alternativa il file `freerouting-<versione>.jar`, che però richiede un Java recente.
2. **Java** – solo se usi il `.jar`. Sul PC ora c'è **Java 1.8** (`java -version` → `1.8.0_51`), **troppo vecchio**
   per le versioni 2.x di Freerouting: serve la versione indicata nelle note di rilascio (per la 2.x è Java 21 o
   superiore). Installa ad esempio un JDK/JRE Temurin 21 e verifica con:

   ```powershell
   java -version
   ```

3. **Telemetria/funzioni online**: se la versione di Freerouting che installi propone al primo avvio statistiche
   d'uso o servizi in rete, disattivali nelle impostazioni. Per la procedura qui sotto non servono.

---

## 1. Preparare la scheda in KiCad (la parte che decide la qualità)

L'autorouter è bravo quanto le regole e il piazzamento che gli dai. Prima di esportare:

### 1.1 Schema e netlist allineati
1. Nell'editor schema: **Strumenti → Aggiorna PCB da schema** (F8) e risolvi ogni avviso.
2. Nell'editor PCB non devono esserci componenti senza footprint o pad senza rete.

### 1.2 Contorno scheda
1. Il contorno sul layer **Edge.Cuts** deve essere **chiuso** (nessun segmento aperto).
2. Controllo: **Ispeziona → Controllo regole progettuali (DRC)** non deve segnalare errori sul contorno.

### 1.3 Piazzamento definitivo
- Lo sbroglio automatico non sposta i componenti: piazza tutto prima (connettore FPC del display, modulo MCU,
  antenna NFC, batteria, pulsanti).
- Orienta i componenti in modo che le ratsnest (linee sottili) si incrocino il meno possibile: un buon piazzamento
  vale più di qualsiasi impostazione dell'autorouter.

### 1.4 Regole e classi di rete (Board Setup)
**File → Impostazioni scheda → Regole progettuali**:
1. **Vincoli**: larghezza minima pista, isolamento minimo, diametro/foro minimo dei via secondo le capacità del
   produttore del PCB (valori dal sito del produttore, non a occhio).
2. **Classi di rete**: nel progetto esistono già `Default`, `EPD_HV`, `NFC`, `POWER`. Per ognuna controlla
   *Isolamento*, *Larghezza pista*, *Diametro via*, *Foro via*: Freerouting le riceve tramite il file DSN e le
   rispetta.
3. Assegna le reti alle classi (pannello *Assegnazioni classi di rete*, per nome o con pattern).

> ⚠ **Regole personalizzate (`segnafoto.kicad_dru`)**: il formato DSN porta a Freerouting solo larghezze,
> isolamenti e via delle classi di rete, **non** le regole DRU personalizzate. Dopo l'importazione il DRC di KiCad
> è l'unico controllo valido su quelle regole.

### 1.5 Piste critiche: a mano e bloccate
Per Segnafoto alcune reti **non vanno lasciate all'autorouter**:
- **`EPD_HV`** (alta tensione del display, FPC pin 1 e vicini): sbroglia a mano con l'isolamento della sua classe.
- **`NFC`** (antenna): la geometria dell'antenna e il suo accoppiamento sono parte del progetto, non piste qualsiasi.
- **Alimentazione principale (`POWER`)** e piste vicino all'antenna BLE del modulo: meglio a mano.

Dopo averle tracciate:
1. Selezionale (doppio clic su una pista seleziona il tratto; oppure filtro di selezione).
2. Tasto destro → **Blocca** (o tasto `L`). Le piste bloccate vengono esportate come fisse e Freerouting non le
   tocca.

### 1.6 Aree vietate (keepout)
- Le **aree regola** (Rule Area) con "Niente piste"/"Niente via" vengono esportate come zone vietate. Il progetto ne
  ha già 10: in Freerouting (passo 3) controlla che compaiano, in particolare sotto l'antenna del modulo.

### 1.7 Piste esistenti
Il PCB contiene già molte piste e via. Decidi cosa vuoi:
- **Completare lo sbroglio esistente**: blocca (`L`) le piste che vuoi conservare; quelle non bloccate possono
  essere spostate dall'ottimizzazione di Freerouting.
- **Ripartire da zero** (solo per le reti non critiche): **Modifica → Cancellazione globale** → spunta *Piste* e
  *Via*, deseleziona *Piste bloccate* se vuoi tenerle. Fallo **su una copia** (vedi 1.9).

### 1.8 Zone di rame (piani GND)
Il progetto ha 16 zone. Due strade:
- **A (consigliata su 2 layer)**: lascia le zone, riempile con `B` prima di esportare. Freerouting le tratta come
  piani e collega i pin di quella rete al piano con dei via.
- **B**: escludi la rete GND dall'autorouter (vedi passo 4.4) e collegala solo con le zone e qualche via a mano
  alla fine.

### 1.9 Copia di sicurezza
Prima di qualsiasi sbroglio automatico salva una copia del PCB (o fai un commit, dopo l'ok di Luca):

```powershell
Copy-Item hardware\kicad\segnafoto.kicad_pcb hardware\kicad\segnafoto_prima_freerouting.kicad_pcb
```

Ricordati di cancellare la copia (o non aggiungerla a git) una volta soddisfatto.

---

## 2. Esportare il file DSN da KiCad

1. Editor PCB → **File → Esporta → Specctra DSN…**
2. Salva come `segnafoto.dsn` nella cartella `hardware/kicad/` (o in una cartella di lavoro: i `.dsn`/`.ses`
   sono file temporanei, non vanno in git).
3. Se KiCad segnala errori (es. footprint con pad senza forma valida, contorno aperto) correggili e riesporta:
   un DSN sbagliato produce sbrogli sbagliati.

---

## 3. Aprire il DSN in Freerouting e controllarlo

1. Avvia Freerouting (menu Start, oppure `java -jar freerouting-<versione>.jar`).
2. **File → Open** → scegli `segnafoto.dsn`.
3. Controlli visivi prima di avviare qualsiasi cosa:
   - il contorno scheda è quello giusto;
   - ci sono **2 layer** (F.Cu e B.Cu);
   - le piste bloccate di KiCad compaiono (e restano ferme);
   - le aree vietate sono visibili, in particolare quella sotto l'antenna del modulo;
   - le ratsnest (linee dritte) collegano i pad attesi.
4. **Rules → Net Classes** (o voce simile): verifica che `EPD_HV`, `NFC`, `POWER`, `Default` abbiano larghezze e
   isolamenti uguali a quelli di KiCad. Se non coincidono, il problema è in KiCad: correggi lì e riesporta, non
   correggere solo in Freerouting.

---

## 4. Impostare l'autorouter

Apri **Settings → Autorouter** (o *Parameter → Autoroute*).

### 4.1 Layer e direzioni preferite
- Lascia attivi **entrambi i layer**.
- Dai direzioni diverse ai due layer (es. F.Cu orizzontale, B.Cu verticale): riduce i via e gli incroci.
- Se vuoi B.Cu quasi tutto piano GND, puoi lasciare B.Cu attivo ma aumentarne il costo (o disattivarlo per lo
  sbroglio e usarlo solo per i via): più via, ma piano di massa più integro.

### 4.2 Opzioni principali
| Opzione | Cosa fa | Consiglio |
|---|---|---|
| Fanout | Prima porta fuori una pista corta da ogni pad SMD | Utile sotto il modulo MCU se è fitto; altrimenti spento |
| Autoroute | Lo sbroglio vero e proprio | Acceso |
| Postroute / Optimize | Accorcia piste, toglie via inutili | Acceso, ma lancialo dopo aver visto lo sbroglio |
| Vias allowed | Permette i via | Acceso (2 layer) |
| Via costs | Quanto "costa" un via | Più alto = meno via ma piste più lunghe |
| Plane via costs | Costo dei via verso i piani (zone) | Più basso se usi il piano GND (strada A) |
| Start ripup costs / passes | Quanto insiste a strappare e rifare | Lascia i default alla prima prova |

Non esistono valori "giusti" in assoluto: parti dai default, guarda il risultato, cambia **un parametro alla volta**.

### 4.3 Proteggere reti singole
In Freerouting puoi anche fissare elementi: seleziona pista/via → **Fix** (o *Make fixed*). Meglio però bloccarli
in KiCad (passo 1.5), così resta tutto nel progetto.

### 4.4 Escludere reti (es. GND, strada B)
**Rules → Nets** (o *Net Classes*): togli la spunta *autoroute* / imposta la rete come non sbrogliabile. In
alternativa, in KiCad, sbroglia e blocca quelle reti prima dell'esportazione.

---

## 5. Lanciare lo sbroglio

1. Premi **Autorouter** nella barra in alto.
2. In basso compaiono passata, reti rimaste da collegare e via: aspetta che il numero di collegamenti
   incompleti arrivi a **0** o smetta di scendere.
3. Se resta bloccato su alcune reti dopo molte passate: **Stop**, guarda dove sono (**Info → Incompletes** o
   simile), torna a KiCad e migliora il piazzamento in quel punto. Forzare più passate raramente risolve.
4. Quando lo sbroglio è completo, avvia l'**ottimizzazione** (*Route optimizer* / *Postroute*), se non era già
   attiva. Può richiedere parecchi minuti: puoi fermarla quando il miglioramento diventa minimo.
5. Controlla il risultato: **Info → Incompletes** = 0, **Info → Violations** (o *Clearance violations*) = 0.

### Alternativa da riga di comando (senza interfaccia)
Utile per rifare lo sbroglio uguale più volte:

```powershell
java -jar freerouting-<versione>.jar -de segnafoto.dsn -do segnafoto.ses -mp 100
```

`-de` file di ingresso, `-do` file di uscita, `-mp` numero massimo di passate. Le opzioni disponibili dipendono
dalla versione: verificale con `java -jar freerouting-<versione>.jar -help`.

---

## 6. Esportare il file SES

1. Freerouting → **File → Export Specctra Session File**.
2. Salva `segnafoto.ses` nella stessa cartella del DSN.
3. (Facoltativo) **File → Save as** per salvare anche lo stato di Freerouting, se vuoi riprendere dopo.

---

## 7. Importare in KiCad

1. Torna nell'editor PCB **senza aver modificato la scheda dopo l'esportazione** (altrimenti i dati non
   coincidono).
2. **File → Importa → Specctra Session…** → scegli `segnafoto.ses`.
3. Le piste e i via di Freerouting sostituiscono quelli non bloccati.
4. Premi **`B`** per riempire di nuovo tutte le zone.

---

## 8. Verifica finale in KiCad (obbligatoria)

1. **Ispeziona → Controllo regole progettuali (DRC)**, con *Riempi tutte le zone prima del DRC* attivo.
   - **0 errori** e **0 collegamenti mancanti**. Qui contano anche le regole di `segnafoto.kicad_dru` che
     Freerouting non conosceva.
2. Controlli a occhio che il DRC non fa:
   - nessuna pista sotto l'antenna del modulo BLE né attraverso l'area dell'antenna NFC;
   - piste `EPD_HV` intatte e lontane dalle altre (sono quelle bloccate: controlla che non siano cambiate);
   - percorsi di massa corti per i condensatori di disaccoppiamento (pista corta pad → via → piano);
   - niente piste a "zig-zag" o angoli inutili: se ci sono, correggili a mano (**Percorso → Ottimizza** o
     ritracciando con `X`).
3. Pulizia: **Strumenti → Pulisci piste e via** (rimuove segmenti ridondanti e via non collegati).
4. Rilancia il DRC fino a 0 errori.
5. Cancella `segnafoto.dsn`, `segnafoto.ses` e la copia di sicurezza quando non servono più (non vanno in git).

---

## 9. Problemi frequenti

| Sintomo | Causa probabile | Rimedio |
|---|---|---|
| Freerouting non parte o dà errore di versione Java | Java 1.8 sul PC | Installer `.msi` con Java incluso, o Java 21+ |
| Molte reti non sbrogliate | Piazzamento troppo fitto o incroci | Ruota/sposta i componenti in KiCad e riesporta |
| Troppi via | Costo via basso, direzioni layer uguali | Aumenta *Via costs*, direzioni diverse per i layer |
| Piste più sottili del previsto | Classi di rete non assegnate in KiCad | Controlla le assegnazioni (passo 1.4) e riesporta |
| DRC in KiCad segnala errori che Freerouting non vedeva | Regole `.kicad_dru` non esportate nel DSN | Correggi a mano, oppure stringi le classi di rete |
| Importazione SES con avvisi su reti mancanti | Scheda modificata dopo l'esportazione | Riesporta il DSN e rifai lo sbroglio |
| Piste attraverso l'area antenna | Area vietata mancante o senza "Niente piste" | Aggiungi/correggi la Rule Area e riesporta |

---

## 10. Riepilogo veloce

1. Schema → PCB aggiornato, contorno chiuso, componenti piazzati.
2. Classi di rete controllate; piste `EPD_HV`, `NFC`, alimentazione a mano e **bloccate**; aree vietate presenti.
3. Copia di sicurezza del `.kicad_pcb`.
4. **File → Esporta → Specctra DSN**.
5. Freerouting: apri DSN, controlla, imposta layer/costi, **Autorouter**, ottimizza.
6. **File → Export Specctra Session File**.
7. KiCad: **File → Importa → Specctra Session**, `B` per le zone.
8. DRC a 0 errori, controlli a occhio, pulizia file temporanei.
