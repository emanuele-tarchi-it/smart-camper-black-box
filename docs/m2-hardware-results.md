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
aspettare valori migliori. La velocità di 1 km/h da fermo è rumore del GPS.

## Notte alla finestra

**Non superata**, 26 dicembre 2026. Dopo una notte con il dispositivo fermo sulla finestra, "Da acceso" era arrivato a
**circa 800 m** e il display indicava ogni tanto 1-2 km/h.

Rileggendo il codice sono emersi tre difetti:

1. un solo punto oltre 3 km/h bastava ad aggiungere tutta la deriva accumulata;
2. un segnale debole per più di 5 secondi era trattato come una galleria, anche da fermi;
3. il limite sui salti partiva dall'ultimo punto contato: dopo ore da fermi, qualunque distanza sembrava possibile.

**Quale abbia prodotto gli 800 m non è dimostrato:** quel firmware non lo registrava. Le velocità di 1-2 km/h non bastano per il primo;
con il segnale al limite il secondo è il più probabile. La [correzione](m2-gps-odometer.md#fermo-o-in-viaggio) riguarda tutti e tre e
conta quanto avrebbe pesato ciascuno dei primi due.

## Prova iniziale della correzione

**Superata**, 26 dicembre 2026, sera, da Emanuele Tarchi. Dispositivo fermo alla finestra, firmware del branch `fix/m2-gps-drift`.
**Non è una notte intera:** la durata non è stata annotata.

| | |
|---|---|
| Stato | GPS OK |
| Velocità indicata | 0-1 km/h |
| "Da acceso" | **0,0 km** |
| `Evitati: picchi` | 16 m |
| Picchi oltre 3 km/h | 3 |
| Deriva massima | 12 m |

I picchi da fermi quindi esistono davvero, anche quando il display indica 0-1 km/h ogni volta che lo si guarda: la prima versione
avrebbe aggiunto quei 16 m. `Evitati: segnale`, minuti di segnale debole e partenze non sono stati riferiti.

## Notte intera con la correzione

**Superata**, 27 dicembre 2026, da Emanuele Tarchi. Dispositivo fermo alla finestra per tutta la notte, contatori letti sul display la mattina.

| | |
|---|---|
| "Da acceso" | **0,0 km** |
| Partenze | **0** |
| Odometro | non cresciuto |
| `Evitati: segnale` | 2.671 m |
| Segnale debole | 267 minuti |
| Picchi oltre 3 km/h | 139 |
| Deriva massima | 161 m |

`Evitati: segnale` sono i metri che la prima versione avrebbe contato scambiando un segnale debole per una galleria. Questo difetto quindi
basta da solo a spiegare una distanza come gli 800 m della prima notte. Resta la causa **più probabile**, non dimostrata: quella notte non
c'erano contatori. `Evitati: picchi` e la durata esatta non sono stati riferiti.

È **una** notte, in **un** posto con segnale spesso debole. Non dice nulla sulla marcia.

## Ora italiana

**Superata**, 27 dicembre 2026, da Emanuele Tarchi. Firmware del commit `ec6808e`, ambiente `m5stack-core-gps`, caricato da Windows sul
Core Basic.

| Prova | Risultato |
|---|---|
| Ora sul display | 11:17 `solare`, uguale al telefono |
| B premuto a lungo sulla pagina GPS | apre "Ora legale automatica: SI" |
| A | cambia in NO; ora invariata, come previsto in inverno; scritta "Sempre ora solare, UTC+1" |
| Spegnimento e riaccensione | NO conservato; poi rimesso SI |
| B premuto brevemente | ODO si apre al rilascio |
| 30 secondi senza premere | ODO si chiude senza salvare, odometro invariato |

**Non provati su hardware:** la scritta `legale`, l'ora estiva e i cambi di marzo e ottobre. Li coprono solo i test nativi.

## Non ancora provato

- Velocità e distanza **in marcia**, e confronto con il cruscotto su un percorso noto.
- Galleria o perdita lunga del segnale.
- La correzione della deriva in manovre, semafori e soste reali, e per una notte nel camper.
- Ora legale e cambio dell'ora.
- Altro uso prolungato.
- Alimentazione definitiva nel camper.

## Non riportato nella prova

- BMS collegato mentre è attivo il GPS: il risultato qui sopra riguarda l'ambiente normale.
- Stato GPS ASSENTE, blocco di ODO sopra i 5 km/h e fattore di correzione appreso, che richiede almeno 50 km.

Per privacy non sono pubblicati posizione, log e valore dell'odometro.
