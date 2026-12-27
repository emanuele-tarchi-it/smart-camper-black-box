# Decisioni che spettano a Emanuele

Finché non vengono prese, il progetto usa la scelta provvisoria indicata: tutte si possono cambiare.

## 1. Quale modulo GPS: decisa

Emanuele usa il modulo che aveva già: M5Stack Module GPS M003 con NEO-M8N, GPIO 16.
[Provato da fermo](m2-hardware-results.md). Per altri moduli: [m2-gps-odometer.md](m2-gps-odometer.md).

## 2. Quando finisce un viaggio

**Provvisorio:** dopo 4 ore di sosta.

| Opzione | Pro | Contro e rischi |
|---|---|---|
| A. Dopo una sosta di 4 ore | automatico; ogni tappa ha i suoi chilometri | una vacanza di 10 giorni diventa molti viaggi |
| B. Solo a mano, dal menu | una vacanza è un viaggio solo, con le sue tappe | se lo dimentichi, viaggi diversi si fondono |
| C. Tappe automatiche dentro viaggi aperti e chiusi a mano | la più fedele a un diario | più voci nel menu e più codice; va aggiunta a M3 |

**Raccomandazione: C**, ma dopo qualche settimana di uso reale con A. Le soste restano nel file con ora e durata: i dati
raccolti prima si potranno riorganizzare.

## 3. Da dove prendere i distributori: decisa

Emanuele ha scelto **OpenStreetMap**, 27 dicembre 2026: copre tutta Europa con un solo formato. Restano gli obblighi della licenza ODbL.
Alternative scartate: anagrafica MIMIT, solo Italia; nessun database, solo rifornimenti a mano.
Dettagli in [m4-fuel-stations.md](m4-fuel-stations.md).

## 4. Pubblicare l'app del diario su GitHub Pages: aperta

**Provvisorio:** non pubblicata. Si usa dal PC; su iPhone solo per una prova, dalla rete di casa.

| Opzione | Pro | Contro e rischi |
|---|---|---|
| A. GitHub Pages, avvio a mano | gratis; iPhone, Android e PC con lo stesso indirizzo; dopo la prima volta va senza rete | chi controllasse l'account GitHub potrebbe sostituire la pagina: verifica in due passaggi necessaria |
| B. Nessuna pubblicazione | nessuno può sostituire il file | su iPhone non si installa |

**Raccomandazione: A**, dopo la prova con un diario di prova del M5Stack. Diario e codice non lasciano comunque il dispositivo.
Dettagli in [m5-app.md](m5-app.md#iphone).
