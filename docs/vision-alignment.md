# M1-M4 e la visione: che cosa va bene, che cosa va cambiato

Lettura del codice nelle PR n. 1, 4, 5, 6 e 7 alla luce del [manifesto](manifesto.md). **Le PR non sono state modificate.**
Nessun punto blocca la prova hardware di M1.

## In sintesi

| PR | Già allineata | Da cambiare | Quando |
|---|---|---|---|
| **M1** | sola lettura, nessuna rete, log senza indirizzi interi né nomi estranei | nome del BMS cablato | M1c |
| **M1b** | un dato vecchio si vede, protezioni sempre visibili | legata al protocollo JBD; testi solo in italiano | M1c, poi con il secondo BMS |
| **M2** | GPS in sola ricezione, posizione mai nel log, correzione manuale | velocità massima e pin cablati | M1c |
| **M3** | locale, testo leggibile, regge le interruzioni | **posizioni in chiaro**; una riga non si può dimenticare; formato proprio | decisione 4, poi M5 |
| **M4** | nessun database incluso, attribuzione obbligatoria | solo distributori, senza tipo né servizi | M7 |

## Nel dettaglio

### 1. Valori di un solo camper nel codice — PR n. 1, 5

`BMS_NAME` in `Config.h` è il modello della batteria di Emanuele, 150 km/h in `TrackFilter.cpp` nasce dal suo Ducato, i pin
stanno in `platformio.ini`. La capacità della batteria invece **non** è cablata: viene dal BMS.

- **Impatto:** un altro camperista deve ricompilare.
- **Alternative:** (a) cambiarlo ora in M1; (b) dopo la prova, in M1c.
- **Raccomandazione: b.** Così la prova usa esattamente il codice già verificato in CI.

### 2. Il display conosce solo il JBD — PR n. 1, 4

`BmsSnapshot` contiene direttamente i tipi di `lib/jbd`, e la pagina celle ne mostra quattro.

- **Impatto:** un altro BMS o una batteria da 24 V richiedono modifiche in più punti.
- **Raccomandazione:** introdurre la lettura generica quando arriva il **secondo** BMS vero da provare, non prima:
  progettarla su un solo esempio porterebbe a sbagliarla.

### 3. Il diario mostra dove sei stato — PR n. 6

È l'attrito più importante. M3 scrive posizione e ora in chiaro: ottimo per "i tuoi file si aprono", debole contro il furto
della scheda.

- **Alternative:** (a) unire M3 così, con l'avviso già presente; (b) aggiungere subito un'opzione per **non** salvare la
  posizione; (c) aspettare il vault.
- **Deciso:** cifrato di norma, con scelta esplicita. M3 non va usata in viaggio finché non è progettato e provato.

### 4. Il formato del diario non è `.scbb` — PR n. 6

Le righe `S1;…` sono descritte e controllate, ma sono un formato nostro.

- **Alternative:** (a) passare ora a JSONL; (b) tenerlo come formato interno del dispositivo e convertirlo in esportazione.
- **Raccomandazione: b.** È compatto, molto provato nei test, e la conversione è senza perdite. Una sola regola: il
  convertitore nasce insieme a `.scbb` 0.1.
- Manca l'identificativo casuale per unire più dispositivi: lo può aggiungere il convertitore.

### 5. Sola aggiunta contro diritto a dimenticare — PR n. 6

Il file non perde nulla se manca corrente, ma non può cancellare una sosta. La soluzione è nell'app, che riscrive un file
nuovo: [privacy-security.md](privacy-security.md).

### 6. I POI sono più dei distributori — PR n. 7

Il prototipo cerca bene, ma un punto non dice se è gasolio, GPL o uno scarico. Serve una versione 2 del file. La logica della
domanda "Hai fatto rifornimento?" resta valida. La decisione n. 3 tende ora verso OpenStreetMap.

### 7. Aggiornamenti dal telefono — tutte

Lo schema di memoria scelto in M1 lascia spazio a una sola copia del firmware: niente aggiornamento senza cavo. Va bene
adesso. È da rivedere quando esisterà l'app.

### 8. Il logbook energia non c'è — nessuna PR

M1 legge già quasi tutto ciò che serve. Mancano somma nel tempo, sessioni e orologio. M3 offre già la scrittura sicura su
scheda, che andrà estratta per usarla in entrambi.

## Che cosa non cambierei

La sola lettura, la logica separata dall'hardware, i test sulle interruzioni, il GPS spento finché non è identificato, la
regola di scrivere che cosa non è provato: sono già la visione, messa in pratica.
