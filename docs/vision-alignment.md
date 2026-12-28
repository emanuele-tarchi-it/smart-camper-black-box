# M1-M4 e la visione: che cosa va bene, che cosa va cambiato

Lettura del codice di M1-M4 alla luce del [manifesto](manifesto.md), del 22 dicembre 2026.

**Aggiornamento del 28 dicembre 2026:** M1-M4 sono in `main`. Il punto 3 è risolto: il diario è sempre cifrato. Il punto 6 resta aperto per i
POI diversi dai distributori; la fonte è decisa, OpenStreetMap.

## In sintesi

| PR | Già allineata | Da cambiare | Quando |
|---|---|---|---|
| **M1** | sola lettura, nessuna rete, log senza indirizzi interi né nomi estranei | nome del BMS cablato | M1c |
| **M1b** | un dato vecchio si vede, protezioni sempre visibili | legata al protocollo JBD; testi solo in italiano | M1c, poi con il secondo BMS |
| **M2** | GPS in sola ricezione, posizione mai nel log, correzione manuale | velocità massima e pin cablati | M1c |
| **M3** | locale, **sempre cifrato**, in sola scrittura, regge le interruzioni | una riga non si può dimenticare; formato proprio | M5 |
| **M4** | nessun database incluso, attribuzione obbligatoria | solo distributori, senza tipo né servizi | M7 |

## Nel dettaglio

### 1. Valori di un solo camper nel codice — PR n. 1, 5

`BMS_NAME` in `Config.h` è il modello della batteria di Emanuele, i limiti di velocità in `lib/gnss/MotionTracker.cpp` nascono dal suo Ducato, i pin
stanno in `platformio.ini`. La capacità della batteria invece **non** è cablata: viene dal BMS.

- **Impatto:** un altro camperista deve ricompilare.
- **Alternative:** (a) cambiarlo ora in M1; (b) dopo la prova, in M1c.
- **Raccomandazione: b.** Così la prova usa esattamente il codice già verificato in CI.

### 2. Il display conosce solo il JBD — PR n. 1, 4

`BmsSnapshot` contiene direttamente i tipi di `lib/jbd`, e la pagina celle ne mostra quattro.

- **Impatto:** un altro BMS o una batteria da 24 V richiedono modifiche in più punti.
- **Raccomandazione:** introdurre la lettura generica quando arriva il **secondo** BMS vero da provare, non prima:
  progettarla su un solo esempio porterebbe a sbagliarla.

### 3. Il diario mostra dove sei stato: risolto

Il 22 dicembre M3 scriveva posizione e ora in chiaro. La versione unita a `main` cifra ogni riga e non può rileggerla:
[V1](vision-decisions.md), [m3-privacy.md](m3-privacy.md).

### 4. Il formato del diario non è `.scbb` — PR n. 6

Le righe del diario, ora cifrate, sono descritte e controllate, ma sono un formato nostro.

- **Alternative:** (a) passare ora a JSONL; (b) tenerlo come formato interno del dispositivo e convertirlo in esportazione.
- **Raccomandazione: b.** È compatto, molto provato nei test, e la conversione è senza perdite. Una sola regola: il
  convertitore nasce insieme a `.scbb` 0.1.
- Manca l'identificativo casuale per unire più dispositivi: lo può aggiungere il convertitore.

### 5. Sola aggiunta contro diritto a dimenticare — PR n. 6

Il file non perde nulla se manca corrente, ma non può cancellare una sosta. La soluzione è nell'app, che riscrive un file
nuovo: [privacy-security.md](privacy-security.md).

### 6. I POI sono più dei distributori — PR n. 7

Il prototipo cerca bene, ma un punto non dice se è gasolio, GPL o uno scarico. Serve una versione 2 del file. La logica della
domanda "Hai fatto rifornimento?" resta valida. La fonte è decisa: OpenStreetMap.

### 7. Aggiornamenti dal telefono — tutte

Lo schema di memoria scelto in M1 lascia spazio a una sola copia del firmware: niente aggiornamento senza cavo. Va bene
adesso. È da rivedere quando esisterà l'app.

### 8. Il logbook energia non c'è — nessuna PR

M1 legge già quasi tutto ciò che serve. Mancano somma nel tempo, sessioni e orologio. M3 offre già la scrittura sicura su
scheda, che andrà estratta per usarla in entrambi.

## Che cosa non cambierei

La sola lettura, la logica separata dall'hardware, i test sulle interruzioni, il GPS spento finché non è identificato, la
regola di scrivere che cosa non è provato: sono già la visione, messa in pratica.
