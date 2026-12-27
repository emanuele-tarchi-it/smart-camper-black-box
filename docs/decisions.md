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

## 3. Da dove prendere i distributori

**Provvisorio:** nessun database, nessuna domanda automatica.

| Opzione | Pro | Contro e rischi |
|---|---|---|
| A. OpenStreetMap | tutta Europa, un solo formato | licenza ODbL da rispettare se distribuisci il file |
| B. Anagrafica MIMIT | dati ufficiali, licenza IODL 2.0 | solo Italia, coordinate da verificare |
| C. Nessuno | niente da mantenere | i rifornimenti si segnano solo a mano |

**Raccomandazione: A** se viaggi anche all'estero, **B** se resti in Italia.
Dettagli in [m4-fuel-stations.md](m4-fuel-stations.md).
