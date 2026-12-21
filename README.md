# Computer di bordo camper

**Ideato e creato da Emanuele Tarchi**

**Milestone M1: dati reali del BMS sul display.** Un M5Stack Core Basic legge via Bluetooth la batteria servizi
LiFePO4 da 320 Ah (BMS JBD/Xiaoxiang) e mostra carica, corrente e tensione.

> **Stato: non ancora provato su hardware.** Né l'M5Stack né il BMS reale sono stati usati finora.

## Stato delle verifiche

| Verifica | Stato |
|---|---|
| Compilazione del firmware con PlatformIO | Riuscita in CI il 21/12/2026: flash 26,7%, RAM statica 12,6%, nessun avviso |
| Test nativi con `pio test` | 30 su 30 in CI il 21/12/2026 |
| CI | Attiva a ogni push e pull request |
| M5Stack Core Basic | **Non provato** |
| BMS reale | **Non provato** |

Aggiornare la tabella quando cambia qualcosa, con data e risultato.

## Cosa mostra

| Batteria (pulsante A) | Celle (pulsante C) | Dati vecchi | BMS non trovato |
|---|---|---|---|
| ![](docs/img/anteprima-3-batteria.png) | ![](docs/img/anteprima-4-celle.png) | ![](docs/img/anteprima-6-dati-vecchi.png) | ![](docs/img/anteprima-2-non-trovato.png) |

Le immagini sono disegnate su PC dal codice dell'interfaccia con dati inventati. Non sono foto del display.

- In alto: stato del collegamento ed età dell'ultimo dato.
- I valori diventano grigi se non si aggiornano da più di 5 secondi (8 per le celle).
- Corrente e potenza: positive in carica, negative in scarica. La potenza è calcolata, tensione per corrente.
- Il pulsante B non ha funzioni in M1.

## Compilare e caricare

Serve [PlatformIO](https://platformio.org/) 6.1.19.

```sh
pio test -e native                 # test su PC
pio run -e m5stack-core            # compila
pio run -e m5stack-core -t upload  # carica via USB
pio device monitor                 # log seriale, 115200 baud
```

Le impostazioni sono in `include/Config.h`: nome Bluetooth, tempi, soglia di "fermo".

## Prova con il BMS reale

1. **Chiudi l'app del BMS sul telefono**, del tutto, e per sicurezza spegni il Bluetooth. Il BMS accetta una sola
   connessione: se il telefono è collegato, l'M5Stack non lo trova.
2. Accendi l'M5Stack vicino alla batteria con il monitor seriale aperto e salva il log.
3. Controlla che la scansione elenchi `DP04S007L4S200A` e annota se annuncia FF00.
4. Attendi "CONNESSO" e annota i valori mostrati.
5. Scollega l'M5Stack, apri l'app e confronta SOC, Ah, tensione, corrente, temperatura e celle.
6. Accendi un carico noto: la corrente deve essere negativa e lo stato SCARICA. Con un caricatore: positiva, CARICA.
7. Allontanati fino a perdere il collegamento: i valori devono diventare grigi e i pulsanti rispondere ancora.
   Al ritorno deve ricollegarsi da solo.
8. Lascialo acceso almeno un'ora e controlla riavvii o errori nel log.

Se resta su "Il BMS non risponde", conserva le righe `RAW` ed `ERR` del log e vedi le
[incertezze sul protocollo](docs/protocollo-jbd.md#incertezze).

## Limiti di M1

- **Sola lettura.** Il firmware invia soltanto le richieste JBD `0x03` e `0x04`. Non contiene comandi di
  configurazione, MOSFET o factory mode.
- **Non è un sistema di protezione.** Mostra dati, non sorveglia la batteria e non dà allarmi. Le protezioni attive
  segnalate dal BMS finiscono nel log, non sul display.
- **BMS omonimi.** Il nome sembra indicare un modello: un camper vicino potrebbe averlo uguale. In quel caso sceglie
  il segnale più forte e scrive "OMONIMI" in basso. Non basta a garantire che sia la batteria giusta.
- Se il nome non corrisponde non si collega ad altri dispositivi FF00, salvo `BMS_ALLOW_SERVICE_ONLY=1`.
- Finché è collegato, l'app del telefono non può usare il BMS.
- La schermata celle mostra le prime quattro.
- Niente GPS, diario, microSD, Wi-Fi, distributori o sincronizzazione.

## Struttura

| Percorso | Contenuto |
|---|---|
| `lib/jbd` | Parser del protocollo, senza Arduino né BLE |
| `lib/bordo_core` | Scelta del BMS, ritmo delle richieste, riconnessione, testi |
| `src/BmsBleClient` | Collegamento BLE, in un task separato |
| `src/Display` | Interfaccia 320x240 |
| `test` | Test nativi |
| `tools/ui_preview` | Disegna l'interfaccia su PC (Linux) |
| `docs/protocollo-jbd.md` | Protocollo, fonti, incertezze |

## Assistenza AI

Codice, test e documentazione di M1 sono stati scritti con Claude (Anthropic) su specifiche di Emanuele. La revisione
di Emanuele e Marvin è richiesta prima di qualunque merge.

## Licenza

Copyright © 2026 Emanuele Tarchi

Questo programma è software libero, distribuito con licenza GNU General Public License versione 3 o, a tua scelta,
qualunque versione successiva (`GPL-3.0-or-later`). È distribuito senza alcuna garanzia. Il testo completo è in
[LICENSE](LICENSE). Le librerie usate mantengono le rispettive licenze.
