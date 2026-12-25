# M2: esito della prova da fermo su hardware reale

**M2 provata da fermo il 25 dicembre 2026**, da Emanuele Tarchi, su **un** M5Stack Core Basic, **un** BMS JBD e **un**
Module GPS NEO-M8N. **Velocità e distanza in marcia non sono ancora state provate.**

| | |
|---|---|
| Scheda | M5Stack Core Basic |
| Modulo GPS | M5Stack Module GPS con u-blox NEO-M8N, identificato da una foto |
| Collegamento | ponticelli di fabbrica: TXD del modulo su GPIO 16, RXD su GPIO 17. SCBB usa solo GPIO 16, in ricezione |
| Firmware | branch `feature/m2-gps-odometer`, compilato in due ambienti: `m5stack-core` e `m5stack-core-gps` |
| Computer | Windows 10, porta `COM3` in quella prova |
| Compilazione e caricamento | riusciti, hash verificati |

## Provato: ambiente normale, senza GPS

| Prova | Risultato |
|---|---|
| BMS JBD reale | collegato; pagine Batteria e Celle corrette |
| Pulsanti | A e C cambiano pagina, B cambia la luminosità |
| Pagina GPS | "GPS SPENTO", "Modulo GPS non configurato", come previsto |
| Inserimento dell'odometro (ODO) | funziona; si annulla da solo dopo circa 30 secondi senza premere |

## Provato: ambiente `m5stack-core-gps`, da fermo

| Prova | Risultato |
|---|---|
| Ricerca dei satelliti | all'aperto passa da CERCO SATELLITI a GPS OK, dopo un po' di tempo |
| Mantenimento del segnale | resta anche rientrando vicino a una finestra |
| Qualità | 5 satelliti, HDOP 3,7 |
| Ora | UTC corretta |
| Da fermo | velocità indicata 1 km/h, "Da acceso" 0,0 km |
| Odometro | il valore inserito a mano resta dopo spegnimento e riaccensione |

Il segnale era **appena sufficiente**: SCBB usa un punto solo con almeno 5 satelliti e HDOP fino a 4. Per una prova in marcia conviene
aspettare valori migliori. La velocità di 1 km/h da fermo è rumore del GPS: sotto 3 km/h la distanza non cresce.

## Non ancora provato

- Velocità e distanza **in marcia**, e confronto con il cruscotto su un percorso noto.
- Galleria o perdita lunga del segnale.
- Uso prolungato, compresa una notte da fermi.
- Alimentazione definitiva nel camper.

## Non riportato nella prova

- BMS collegato mentre è attivo il GPS: il risultato qui sopra riguarda l'ambiente normale.
- Stato GPS ASSENTE, blocco di ODO sopra i 5 km/h e fattore di correzione appreso, che richiede almeno 50 km.

Per privacy non sono pubblicati posizione, log e valore dell'odometro.
