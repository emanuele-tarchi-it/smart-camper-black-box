# Architettura

## Principi

- **Sola lettura sul BMS.** `lib/jbd` conosce due richieste, `0x03` e `0x04`, e non offre modo di inviare altri byte.
  In tutto il firmware c'è un solo punto che scrive su FF02: `BmsBleClient::send`.
- **Local-first.** Nessun account, cloud o telemetria. Il Wi-Fi non viene acceso.
- **Logica separata dall'hardware.** Tutto ciò che decide sta in `lib/` e gira anche su PC. `src/` collega le decisioni a
  radio, display e pulsanti.
- **Il tempo arriva da fuori.** La logica riceve i millisecondi come parametro: i test simulano ore in un istante.
- **Un dato vecchio si vede.** Ogni valore ha un'età; quando è troppo alta diventa grigio.

## Moduli

| Modulo | Compito | Hardware |
|---|---|---|
| `lib/jbd` | Frame e decodifica del protocollo JBD | no |
| `lib/bordo_core` | Scelta del BMS, ritmo delle richieste, riconnessione, avvisi, testi | no |
| `lib/gnss` | Frasi NMEA, stato fermo o in viaggio, odometro | no |
| `lib/diary` | Annota le partenze e le soste decise da `lib/gnss`, scrive le righe del diario | no |
| `lib/diary_reader` | Decifra e interpreta il diario: riferimento per i test, **fuori dal firmware**. L'app M5 segue le stesse regole | no |
| `lib/fuel` | M4: controllo del file dei distributori, ricerca e domanda sul rifornimento | no |
| `lib/common` | CRC e inserimento di numeri | no |
| `src/BmsBleClient` | Bluetooth, task `bms` sul core 0 | sì |
| `src/GpsReceiver` | UART2 in sola ricezione | sì |
| `src/OdometerStore` | Odometro nella memoria interna (NVS) | sì |
| `lib/vault` | Cifratura in sola scrittura, codice di recupero e menu con i pulsanti. Usa libsodium | no |
| `src/SdCard` | File cifrato su microSD | sì |
| `src/StationCard` | File dei distributori su microSD, in sola lettura | sì |
| `src/NvsKeyStore` | Chiavi per scrivere il diario nella memoria interna: non bastano per leggerlo | sì |
| `src/Display` | Interfaccia 320x240 | solo M5GFX, disegnabile anche su PC |
| `src/main` | Avvio, pulsanti, ridisegno | sì |

L'app del diario (M5) sta in `app/`: JavaScript senza framework, un file per crittografia, significato, file, esportazioni e schermate.
`tools/build_app.py` la unisce in una pagina sola. Dettagli: [m5-app.md](m5-app.md).

## Flusso dei dati

```text
BMS --BLE--> callback NimBLE --coda--> task "bms" --mutex--> BmsSnapshot --copia--> loop: Display e pulsanti
```

La callback NimBLE copia soltanto. Il task `bms` ricompone, valida, decodifica e decide le riconnessioni. Il loop
principale legge una copia dello stato e non aspetta mai il Bluetooth.

Il GPS viene letto nel loop principale: a 9600 baud arrivano meno di mille caratteri al secondo e il buffer ne tiene
1024, quindi non serve un altro task.

Il diario scrive sulla microSD dal loop principale, nello stesso task del display: i due condividono il bus SPI e così
non si sovrappongono mai.

**Posizione e log:** la posizione appare sul display e, da M3, nel diario sulla microSD: solo dopo l'attivazione e solo cifrata,
senza che il M5Stack possa rileggerla. Non viene mai scritta sulla seriale.

## Controlli automatici

Su ogni PR: ricerca di segreti e dati personali (anche nella cronologia), test nativi, vettore di prova del formato del diario, nessun
codice di lettura del diario nel firmware, app del diario in quattro browser, compilazione su Linux e macOS senza
avvisi nel nostro codice, memoria usata.
