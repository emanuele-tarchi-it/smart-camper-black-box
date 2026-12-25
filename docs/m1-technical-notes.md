# M1: limiti e dettagli tecnici

## Stato delle verifiche

| Verifica | Stato |
|---|---|
| Compilazione con PlatformIO | Riuscita in CI su Linux e, nella prova, su Windows. Su macOS riuscita in CI sul commit `045979b`, con lo stesso firmware |
| Test nativi | Superati in CI |
| M5Stack Core Basic | **Provato** il 23/12/2026, una scheda |
| BMS reale | **Provato** il 23/12/2026, un BMS JBD a 4 celle |
| Scarica, ricollegamento | **Provati** il 25/12/2026 con il firmware M1b: [esito](m1b-hardware-results.md) |
| Uso prolungato, alimentazione definitiva, marcia | **Non provati** |

Risultati e limiti della prova: [m1-hardware-results.md](m1-hardware-results.md).

## Schermate

| Batteria (pulsante A) | Celle (pulsante C) | Dati vecchi | BMS non trovato |
|---|---|---|---|
| ![](img/anteprima-3-batteria.png) | ![](img/anteprima-4-celle.png) | ![](img/anteprima-6-dati-vecchi.png) | ![](img/anteprima-2-non-trovato.png) |

Immagini disegnate su PC dal codice dell'interfaccia (`tools/ui_preview`) con dati inventati: non sono foto.

- In alto: stato del collegamento ed età dell'ultimo dato.
- I valori diventano grigi se non si aggiornano da più di 5 secondi (8 per le celle).
- Corrente e potenza sono positive in carica e negative in scarica. La potenza è calcolata: tensione per corrente.
- Sotto 0,1 A lo stato è FERMO.

## Limiti

- **Sola lettura.** Invia soltanto le richieste JBD `0x03` e `0x04`. Non contiene comandi di configurazione, MOSFET o
  factory mode.
- **Non è un sistema di protezione.** In M1 le protezioni attive segnalate dal BMS finiscono solo nel log.
- **BMS omonimi.** Il nome sembra indicare un modello: un camper vicino potrebbe averlo uguale. In quel caso sceglie il
  segnale più forte e scrive "OMONIMI". Non basta a garantire che sia la batteria giusta.
- Se il nome non corrisponde non si collega ad altri dispositivi FF00, salvo `BMS_ALLOW_SERVICE_ONLY=1`.
- Finché SCBB è collegato, l'app del telefono non può usare il BMS.
- La schermata celle mostra le prime quattro.
- **Log diradato.** Non scrive ogni lettura: `DATI` ogni 30 secondi, `CELLE` e `frammento` ogni 60, dopo le prime. Una singola
  richiesta senza risposta viene ripetuta senza comparire nel log.

## Struttura

| Percorso | Contenuto |
|---|---|
| `include/Config.h` | Nome Bluetooth, tempi, soglie |
| `lib/jbd` | Parser del protocollo, senza Arduino né BLE |
| `lib/bordo_core` | Scelta del BMS, ritmo delle richieste, attese, testi |
| `src/BmsBleClient` | Collegamento BLE, in un task separato |
| `src/Display` | Interfaccia 320x240 |
| `test` | Test nativi |
| `tools/ui_preview` | Disegna l'interfaccia su PC (Linux) |
| `tools/check_privacy.py` | Cerca segreti e dati personali; gira in CI |

## Versioni fissate

espressif32 6.13.0 (Arduino-ESP32 2.0.17), M5Unified 0.2.29, M5GFX 0.2.36, NimBLE-Arduino 2.5.2, Unity 2.6.1,
PlatformIO 6.1.19.
