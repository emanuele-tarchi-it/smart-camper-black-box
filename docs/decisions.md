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

## 4. App Android senza M5Stack: decisa, con due scelte provvisorie

Emanuele, 30 dicembre 2026: il M5Stack resta il cuore e la scatola nera del camper; l'app si usa anche da sola. Niente account, cloud,
abbonamenti o hardware obbligatori.

| Provvisorio | Alternativa |
|---|---|
| il diario del telefono si apre senza impronta: nessuna barriera, ma chi ha il telefono sbloccato lo legge | impronta o PIN, facoltativi |
| la posizione si legge solo a richiesta | registrazione automatica, con un servizio in sottofondo e più batteria |
