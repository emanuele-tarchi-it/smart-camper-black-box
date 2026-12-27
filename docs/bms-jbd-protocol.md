# Protocollo JBD: cosa usa M1, fonti, incertezze

Provato il 23 e il 25/12/2026 sul BMS del camper: il display e l'app mostravano gli stessi valori (in scarica il
confronto non è stato fatto). La corrente era **positiva** in carica e **negativa** in scarica. Non ancora osservati sul BMS reale: bit di protezione attivi e MOS disattivati.

## BLE

| Elemento | UUID | Fonte |
|---|---|---|
| Servizio | FF00 | specifiche M1, [3] |
| Notifiche (risposte) | FF01 | specifiche M1, [3] |
| Scrittura (richieste) | FF02 | specifiche M1, [3] |

Le richieste usano la scrittura senza risposta se FF02 la dichiara, altrimenti quella con risposta.
L'unica altra scrittura è l'attivazione delle notifiche su FF01, prevista dallo standard BLE.

## Frame

Richiesta: `DD A5 <comando> 00 <checksum> 77`. M1 conosce solo `0x03` e `0x04`.

Risposta: `DD <comando> <stato> <lunghezza> <dati> <checksum 2 byte> 77`

Checksum: complemento a due a 16 bit della somma di stato, lunghezza e dati, byte alto per primo.

## Risposta 0x03 (interi a 16 bit, byte alto per primo)

| Byte | Campo | Conversione | Uso in M1 |
|---|---|---|---|
| 0-1 | tensione totale | x 10 mV | display |
| 2-3 | corrente con segno | x 10 mA, positiva = carica | display |
| 4-5 | capacità residua | x 10 mAh | display |
| 6-7 | capacità nominale | x 10 mAh | display |
| 8-9 | cicli | | log |
| 10-11 | data di produzione | | non usato |
| 12-15 | bilanciamento | | non usato |
| 16-17 | protezioni | un bit ciascuna | log; display da M1b |
| 18 | versione software | | non usato |
| 19 | SOC | % | display |
| 20 | MOS | bit 0 carica, bit 1 scarica | log; display da M1b |
| 21 | numero celle | | log |
| 22 | numero sensori | | |
| 23... | temperature | (valore - 2731) / 10 °C | display (prime due), log |

Offset e unità coincidono in [1], [2] e [3]. Il segno della corrente è dichiarato in [2].

### Bit di protezione (byte 16-17), da [2]

| Bit | Protezione | Bit | Protezione |
|---|---|---|---|
| 0 | cella, tensione alta | 7 | scarica, temperatura bassa |
| 1 | cella, tensione bassa | 8 | carica, corrente alta |
| 2 | totale, tensione alta | 9 | scarica, corrente alta |
| 3 | totale, tensione bassa | 10 | corto circuito |
| 4 | carica, temperatura alta | 11 | errore del circuito di misura |
| 5 | carica, temperatura bassa | 12 | blocco software dei MOS |
| 6 | scarica, temperatura alta | 13-15 | riservati |

## Risposta 0x04

Due byte per cella, in mV [2] [3].

## Incertezze

1. **Risposte con `A5` al posto del comando.** Alcune catture pubbliche [4] mostrano `DD A5 00 1B ...`.
   Il parser le rifiuta come "header inatteso" e le scrive nel log. Il BMS provato risponde invece con `0x03` e `0x04`, come previsto. Se succede con altri BMS, servono quei log.
2. **Autenticazione.** Moduli JBD recenti potrebbero chiedere una password prima di rispondere. M1 non la
   gestisce: il sintomo sarebbe "Il BMS non risponde" a connessione riuscita. Il BMS provato non l'ha chiesta.
3. **Checksum delle risposte di errore.** Le fonti non dicono se includa lo stato. Con stato 0 è indifferente;
   per i frame di errore vuoti sono accettate entrambe le letture.
4. **Byte aggiuntivi in 0x03.** Se presenti dopo le temperature sono ignorati. Il BMS provato ne manda 9, di significato non verificato.
5. **Corrente a riposo.** Sotto 0,1 A il display scrive FERMO. La soglia è una scelta, non un dato del BMS.
6. **Comando non protetto.** Il checksum non copre il byte del comando.

## Frame nei test

- **Pubblicati**, checksum ricalcolati: 0x03 da [1]; 0x03 con -20,12 A, ricostruito dalla descrizione campo per
  campo di [2]; 0x04 a 15 celle da [2].
- **Pubblicato ma malformato**: in [2] l'esempio esadecimale di 0x03 ha due byte in meno di quanto dichiara. È usato
  come caso da rifiutare.
- **Reali**: un 0x03 e uno 0x04 letti dal BMS del camper il 23/12/2026, a riposo.
- **Sintetici**: gli altri 4S da 320 Ah, compresi quelli in scarica. Non sono catture del BMS del camper.

## Fonti

1. powermon, <https://jblance.github.io/powermon/protocol_docs/jkv4/>
2. Documento del protocollo JBD in inglese, <https://forum.mypower.cz/download/file.php?id=27163>
3. Analisi dell'app, <https://git.mannheim.ccc.de/C3MA/berger-ble-commands/src/branch/main/docs/ble-flow.md>
4. Endless Sphere, <https://www.endless-sphere.com/sphere/threads/generic-chinese-bluetooth-bms-communication-protocol.91672/>
