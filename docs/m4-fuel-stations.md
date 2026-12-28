# M4: "Hai fatto rifornimento?"

**Stato, 27 dicembre 2026:**

- **Convertitore: provato davvero** su Windows, con lo scaricamento reale di Italia, San Marino e Vaticano.
- **Firmware: provato in parte su un M5Stack.** Lettura dell'elenco dalla microSD e numero sulla schermata `Distributori`:
  [esito](#prova-sul-m5stack).
- **La domanda dopo una sosta su strada non è ancora stata provata.**
- Nel repository non c'è alcun database di distributori.

## Idea

Quando il camper si ferma accanto a un distributore, SCBB fa una domanda. Con "sì" salva un rifornimento da completare
(M3), con l'ora di inizio della sosta. Tutto avviene offline.

## Da dove prendere i distributori

| | A. OpenStreetMap | B. Anagrafica MIMIT | C. Nessun database |
|---|---|---|---|
| Copertura | Europa e mondo | solo Italia | ovunque |
| Licenza | [ODbL](https://www.openstreetmap.org/copyright/it): attribuzione e condivisione allo stesso modo del database derivato | [IODL 2.0](https://www.mimit.gov.it/it/open-data): attribuzione | nessuna |
| Pro | un solo formato per tutti i viaggi, corretto dalla comunità | dati ufficiali, aggiornati ogni giorno | niente da scaricare o aggiornare |
| Contro | copertura variabile, obblighi ODbL da rispettare con cura | coordinate dichiarate dai gestori, da verificare; all'estero non serve | nessuna domanda automatica: resta "Rifornimento adesso" di M3 |
| Rischio | distribuire il file senza rispettare la licenza | il file contiene anche dati dei gestori: vanno scartati, servono solo le coordinate | dimenticare i rifornimenti |

**Scelta di Emanuele, 27 dicembre 2026: A, OpenStreetMap.** Il file dei distributori resta **separato** dal firmware, con licenza e attribuzione
proprie, e contiene solo i Paesi che servono: [licenza dei dati](#licenza-dei-dati).

Alternative e motivi: [decisions.md](decisions.md).

## Dimensioni stimate

4 byte per distributore più 8 per ogni cella di 0,1 gradi occupata, più 92 di intestazione.

| Area | Distributori | File stimato |
|---|---|---|
| Italia | circa 20.000 | 80 KB + celle, circa 110 KB |
| Più Paesi europei | ipotesi: 100.000 | 400 KB + celle, sotto 1 MB |

Il numero per l'Italia si ricava da un [comunicato MIMIT](https://www.mimit.gov.it/it/notizie-stampa/carburanti-mimit-quasi-il-60-distributori-ha-ridotto-prezzi-controlli-gdf-su-chi-non-ha-ancora-adeguato)
che indica 12.107 impianti come quasi il 60% del totale. Quello europeo è un'ipotesi di lavoro, non un dato.
Il numero di celle è una stima. Su microSD lo spazio non è un problema: conta leggere poco per ogni ricerca.

## Formato del file

Interi little-endian.

| Posizione | Byte | Contenuto |
|---|---|---|
| 0 | 4 | `SCBF` |
| 4 | 1+3 | versione (1), riservati |
| 8 | 4 | numero di celle |
| 12 | 4 | numero di distributori |
| 16 | 4 | data dei dati, UTC; con più Paesi, la più vecchia |
| 20 | 4 | CRC32 di tutto ciò che segue l'intestazione |
| 24 | 64 | attribuzione in ASCII, completata con zeri. Obbligatoria: senza, il file viene rifiutato |
| 88 | 4 | CRC32 dell'intestazione |
| 92 | 8 × celle | id della cella, indice del primo distributore; in ordine di id |
| poi | 4 × distributori | scarto di latitudine e longitudine nella cella, 16 bit ciascuno, in ordine |

Il firmware rifiuta un file oltre 2 MB: controllarlo tutto bloccherebbe troppo a lungo i pulsanti. Sono più di 400.000 distributori.

Le celle sono di 0,1 gradi, id = riga × 3600 + colonna, con riga = (latitudine + 90) × 10 e colonna = (longitudine + 180) × 10, per difetto. Lo
scarto è la parte restante × 65536. CRC32 è quello di zip. La precisione è circa 17 cm. Nome, marca e prezzi non ci sono:
non servono alla domanda e invecchiano subito.

La ricerca (`lib/fuel/StationIndex`) legge le 9 celle intorno al punto con una ricerca binaria. Nel test con 20.000
distributori legge meno di 2,5 KB su circa 160.

### File di prova

Quattro distributori **inventati**, in mezzo all'oceano. Lo scrive il programma per PC e lo legge il firmware: i test di entrambi lo
confrontano byte per byte.

```text
5343424601000000030000000400000000d2496bc804d698286329204f70656e
5374726565744d617020636f6e7472696275746f7273204f44624c206f70656e
7374726565746d61702e6f72672f636f7079726967687400702de87530623100
0000000048773100010000006493310003000000beff41000080008099990080
00800080
```

## Nel firmware

Serve un [diario attivo](m3-trip-diary.md) e l'ambiente con il GPS, `m5stack-core-gps`. Senza diario la domanda non compare e il file non
viene letto.

- **All'avvio** il file viene controllato per intero. Nel log: `DISTR`, stato, numero di distributori, durata. Mai posizioni o esiti.
- **A ogni sosta** si cerca una volta sola, dopo tre minuti. Il file resta aperto solo per la ricerca. Se nel frattempo la microSD è stata
  cambiata, il file nuovo viene prima ricontrollato per intero.
- **Solo lettura:** il firmware non scrive mai `distributori.scbf`.

| Domanda | |
|---|---|
| `NO` / `SI` / `DOPO` | pulsanti sinistro, centrale, destro. Per un secondo dopo la comparsa non rispondono: chi stava premendo per altro non risponde per sbaglio |
| Sullo schermo | ora della sosta, attribuzione dei dati, avvisi della batteria |
| Con un menu aperto | aspetta che si chiuda |
| Senza risposta | dopo 30 minuti vale "dopo" e tornano le pagine normali |
| `SI` ma la microSD non salva | `NON SALVATO`, e vale "dopo" |

`DIARIO` → `MENU` → `Distributori` mostra quanti sono, la data dei dati, l'attribuzione e dove trovare la licenza. Aprendola il file viene
ricontrollato.

| Se il file | Schermata `Distributori` | Il resto |
|---|---|---|
| manca, o manca la microSD | `Elenco non trovato` | funziona; "Rifornimento adesso" resta nel menu |
| è rovinato, troppo grande o illeggibile | `Elenco rovinato` | come sopra |
| torna a posto | si riprende da soli alla sosta successiva, o aprendo `Distributori` | |

Senza microSD il diario non registra nulla, quindi nemmeno un rifornimento a mano: è la regola di M3.

## Quando chiedere

**Le soste le decide `MotionTracker`**, lo stesso stato di [odometro e diario](m2-gps-odometer.md#fermo-o-in-viaggio). La domanda non ha
soglie di velocità proprie: prima ne aveva, e un solo picco del GPS oltre 3 km/h azzerava l'attesa. In
[una notte alla finestra](m2-hardware-results.md#notte-intera-con-la-correzione) i picchi sono stati 139.

- La sosta comincia a `haltMs()` e il distributore si cerca da `haltPoint()`: picchi e deriva non spostano né l'ora né il punto.
- In `POSSIBILE PARTENZA` la domanda si nasconde; in `IN VIAGGIO` vale "dopo".
- Una domanda nuova si apre solo con il segnale GPS presente: senza, il camper potrebbe essere ripartito.
- Un diario nuovo parte da zero: le soste di prima dell'attivazione non si chiedono.
- Acceso da fermo non chiede nulla finché non ha viaggiato: non sa quando è cominciata la sosta.

| Regola | Valore proposto | Evita |
|---|---|---|
| Distanza dal distributore | 80 m | soste nelle vicinanze |
| Sosta minima | 3 minuti | semafori e code; ogni ripartenza confermata azzera il conto |
| Una domanda per sosta | finché non ci si allontana di 500 m | insistenza, notte accanto a un distributore |
| Silenzio dopo un "sì" | 20 km | doppioni |
| Rifornimento già inserito a mano | nessuna domanda | doppioni |
| In marcia | mai | distrazione |

| Risposta | Effetto |
|---|---|
| Sì | rifornimento da completare, con l'ora di inizio sosta |
| No | silenzio fino alla sosta successiva |
| Ricordamelo dopo | ripropone alla prossima sosta normale, al massimo due volte |
| Nessuna, e si riparte o passano 30 minuti | come "dopo" |

Se ne rimandi due, viene ricordata la più recente. L'altra può restare nel diario solo come sosta: il M5Stack non rilegge il
diario, quindi trasformarla in rifornimento spetta alla futura app (M5).

## Limiti noti

- Le soglie non sono mai state provate su strada.
- Se il M5Stack si spegne con il motore, riaccendendolo al distributore non chiede: serve un'alimentazione continua.
- Sotto una tettoia senza segnale la domanda arriva solo quando il segnale torna.
- Nei piazzali molto grandi il punto sulla mappa può distare più di 80 m dalla pompa.
- Un bar accanto a un distributore è indistinguibile da un rifornimento: per questo si chiede e non si registra da soli.
- Alcuni distributori per barche sono segnati come gli altri. I dati di OpenStreetMap possono mancare o essere vecchi.
- Le domande rimandate non sopravvivono allo spegnimento, per scelta: conservarle vorrebbe dire tenere ora e luogo in chiaro nella memoria
  interna. Il rifornimento già salvato e da completare invece resta: se ne conserva solo il numero di riga.
- Dopo uno spegnimento si perde anche il silenzio di 20 km che segue un "sì".
- Controllo e ricerca bloccano per poco i pulsanti: il controllo ha richiesto 181 ms, la ricerca va ancora misurata.

## Preparare la microSD

`tools/fuel_stations.py` scarica i distributori dei Paesi scelti e scrive il file. Basta Python, senza altro da installare. In PowerShell,
con la microSD nel computer e la sua lettera al posto di `E:`:

```powershell
cd C:\vanlibre\scbb
..\venv\Scripts\python tools\fuel_stations.py --self-test
..\venv\Scripts\python tools\fuel_stations.py E:\ IT SM VA
..\venv\Scripts\python tools\fuel_stations.py --near E:\scbb\distributori.scbf
```

Il primo comando deve dare solo righe `ok`. L'ultimo chiede un punto e dice quanto dista il distributore più vicino: serve a controllare
qualche distributore che conosci. Il punto resta sul computer e non viene salvato.

- Scrive `scbb/distributori.scbf` e `scbb/distributori-licenza.txt`. Non tocca il diario né altri file.
- Se il server interrompe la risposta, se manca un Paese o se la scrittura non torna, **resta il file vecchio**.
- I Paesi si indicano con [due lettere](https://it.wikipedia.org/wiki/ISO_3166-1_alpha-2). Ogni volta il file si rifà da capo: indicali tutti.
- Basta una o due volte l'anno. Usa [Overpass](https://wiki.openstreetmap.org/wiki/Overpass_API), un servizio gratuito e condiviso: una
  richiesta per Paese, una alla volta. Riceve l'indirizzo Internet del computer e i Paesi chiesti, nient'altro.
- Con `--json` si parte da risposte di Overpass già scaricate, con `out center` in formato JSON.

Il M5Stack non scarica nulla.

**Che cosa viene tenuto:** gli oggetti `amenity=fuel`. Sono esclusi quelli con `access`, `motor_vehicle` o `motorcar` uguale a `private` o
`no`. Di un'area si usa il centro. Se un distributore è disegnato due volte restano due punti: per la domanda non cambia nulla.

**Stato: provato davvero** il 27 dicembre 2026 su Windows, con `IT SM VA`: 22.724 distributori, `distributori.scbf` di 114.444 byte sulla
microSD, licenza accanto, diario già presente intatto. In CI gira con dati inventati, su Windows e Linux. **Il confronto con un campione di
distributori conosciuti non risulta ancora fatto.**

## Licenza dei dati

I dati sono © OpenStreetMap contributors, con licenza [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/), diversa dalla GPL del
codice. Il file per la microSD è un database derivato.

| Caso | Che cosa serve |
|---|---|
| Lo prepari per te | nessun obbligo di pubblicarlo |
| Lo dai ad altri, anche dentro un kit | attribuzione, stessa licenza ODbL e offerta del database in forma leggibile da un programma: consegna i due file insieme |
| Il display usa i dati | l'attribuzione che è nel file compare **nella domanda stessa** e nella schermata `Distributori` |

Per questo l'attribuzione è **dentro** il file, che senza viene rifiutato, e il testo della licenza lo accompagna. **Nel repository non ci sono
dati di OpenStreetMap**, solo un file di prova inventato. Fonti: [copyright di OpenStreetMap](https://www.openstreetmap.org/copyright),
[linee guida sull'attribuzione](https://osmfoundation.org/wiki/Attribution),
[domande legali](https://osmfoundation.org/wiki/Licence_and_Legal_FAQ). È una sintesi, non un parere legale: prima di distribuire il file
la licenza va riletta.

## Passi per completarla

1. ~~Scelta della fonte~~: OpenStreetMap. 
2. ~~Programma di conversione~~: scritto e provato con lo scaricamento vero. Resta un campione di distributori conosciuti.
3. ~~Lettura da microSD, domanda e attribuzione sul display~~: scritte. Sul M5Stack è provata
   [solo la lettura dell'elenco](#prova-sul-m5stack); il resto è qui sotto.
4. Prove su strada e taratura delle soglie.

## Prova sul M5Stack

**Parziale**, 27 dicembre 2026, su **un** M5Stack Core Basic, con il firmware del commit `fdc3a4d` caricato via USB.

| Prova | Risultato |
|---|---|
| Caricamento | riuscito, hash verificati |
| Elenco all'avvio, dal log | file pronto, **22.724** distributori: lo stesso numero scritto dal convertitore |
| Controllo dell'intero file | **181 ms**, una sola misura |
| Diario cifrato, dal log | 2 righe, 0 rovinate, 0 mancanti |
| BMS | collegato |
| Schermata `Distributori` | `22724 in elenco`, confermato sul display da Emanuele Tarchi |

**Non provati:** la domanda vicino a un distributore, le risposte, le soglie e tutte le voci ancora aperte qui sotto.

## Da verificare sul M5Stack

Da fermi, con un **diario di prova**. Caricamento, in PowerShell, con la propria porta al posto di `COM3`:

```powershell
cd C:\vanlibre\scbb
$env:PLATFORMIO_CORE_DIR = "C:\vanlibre\pio"
..\venv\Scripts\pio run -e m5stack-core-gps -t upload --upload-port COM3
..\venv\Scripts\pio device monitor -p COM3 -b 115200
```

- [x] All'avvio il log dice `DISTR` `file pronto; distributori 22724`. Controllo in 181 ms.
- [ ] Heap libero dopo un'ora.
- [x] `DIARIO` → `MENU` → `Distributori`: numero giusto.
- [ ] Nella stessa schermata: data, attribuzione e licenza leggibili, nulla tagliato.
- [ ] "Rifornimento adesso" salva come prima e batteria, GPS e odometro funzionano.
- [ ] Dal computer, rinominare il file: `Elenco non trovato`, il rifornimento a mano salva ancora.
- [ ] Una **copia** accorciata al posto del file: `Elenco rovinato`, il resto funziona. Poi rimettere quello buono.
- [ ] microSD tolta e rimessa ad apparecchio acceso: nessun riavvio.

In viaggio, con l'apparecchio **acceso senza interruzioni** e guardando lo schermo solo da fermi:

- [ ] Sosta di oltre tre minuti a un distributore: compare la domanda. `SI`, poi `DIARIO 1`.
- [ ] Spegnere e riaccendere: `DIARIO 1` è ancora lì e "Completa l'ultimo" funziona.
- [ ] Sosta lontano da distributori, semafori e code: nessuna domanda.
- [ ] `NO`, `DOPO` e ripartenza senza rispondere si comportano come in tabella.

Il log non contiene posizioni, ma racconta orari e soste: non pubblicarlo.
