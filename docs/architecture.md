# Architettura

## Principi

- **Sola lettura sul BMS.** `lib/jbd` conosce due richieste, `0x03` e `0x04`, e non offre modo di inviare altri byte.
  In tutto il firmware c'è un solo punto che scrive su FF02: `BmsBleClient::send`.
- **Local-first.** Nessun account, cloud o telemetria. Il Wi-Fi non viene acceso.
- **Privato per impostazione.** Ogni dato nasce privato. Diventa pubblico solo passando da un'esportazione voluta, con
  anteprima.
- **Per tutti i camper.** Nessun valore di un veicolo particolare nel codice: sta in un profilo.
- **Il nucleo non conosce i moduli.** Togliere un modulo non rompe nulla.
- **Logica separata dall'hardware.** Tutto ciò che decide sta in `lib/` e gira anche su PC. `src/` collega le decisioni a
  radio, display e pulsanti.
- **Il tempo arriva da fuori.** La logica riceve i millisecondi come parametro: i test simulano ore in un istante.
- **Un dato vecchio si vede.** Ogni valore ha un'età; quando è troppo alta diventa grigio.

## Moduli di oggi

| Modulo | Compito | Hardware |
|---|---|---|
| `lib/jbd` | Frame e decodifica del protocollo JBD | no |
| `lib/bordo_core` | Scelta del BMS, ritmo delle richieste, riconnessione, avvisi, testi | no |
| `lib/gnss` | Frasi NMEA, stato fermo o in viaggio, odometro | no |
| `lib/diary` | Annota le partenze e le soste decise da `lib/gnss`, scrive le righe del diario | no |
| `lib/diary_reader` | Decifra e interpreta il diario: riferimento per la futura app e per i test, **fuori dal firmware** | no |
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
codice di lettura del diario nel firmware, compilazione su Linux e macOS senza
avvisi nel nostro codice, memoria usata.

# Dove stiamo andando

Da qui in poi è **progetto**, non codice esistente.

## Strati e confini

```text
            app compagna locale (altro programma, stesso formato .scbb)
                          ^ file, mai un servizio
  ------------------------|------------------------------------------
  moduli opzionali   GPS · POI · solare/DC-DC · acqua · OBD · LoRa · ...
                          | eventi, letture con unita', eta' e provenienza
  nucleo             batteria · energia · diario · profilo · registro
                          | interfacce
  adattatori         JBD/BLE · NMEA · microSD · display · pulsanti
```

| Regola | Motivo |
|---|---|
| Le frecce vanno solo verso il nucleo: nessun modulo ne chiama un altro | si aggiungono e tolgono da soli |
| Ogni lettura porta valore, unità, età, provenienza | un dato stimato non passa per misurato |
| Un modulo assente è uno stato normale, non un errore | un camper del 1989 non ha OBD |
| Un modulo che si blocca non ferma batteria e pulsanti | come già il task Bluetooth |
| Nessun modulo scrive su batteria, gas, motore | SCBB osserva |
| Solo il registro scrive su microSD | un unico punto con le garanzie contro le interruzioni |
| Solo l'esportazione può creare dati pubblici | un unico punto da controllare |

## Profili: un camper, una configurazione

| Sezione | Esempi | Oggi |
|---|---|---|
| Veicolo | nome, velocità massima plausibile, altezza | velocità in `lib/gnss` |
| Batteria | nome Bluetooth, tipo, riserva, soglia di riposo | `include/Config.h`, si cambia solo ricompilando |
| BMS | protocollo e capacità dichiarate | solo JBD |
| Hardware | scheda, pin GPS, microSD | `Config.h` e `platformio.ini` |
| Preferenze | lingua, luminosità, fuso, notte | testi solo in italiano |

- Un file di testo `profile.json` sulla microSD, con copia nella memoria interna: senza scheda SCBB funziona uguale.
- Un profilo sbagliato non blocca l'avvio: si usano i valori sicuri e lo si dice.
- La prima configurazione si fa dall'app o scegliendo dalle liste sul display, senza scrivere codice.
- Il profilo di Emanuele diventa un **esempio**, non il valore predefinito.

**Altri BMS.** Il nucleo dovrà usare una lettura generica (tensione, corrente, SOC, celle, temperature, protezioni) e ogni
protocollo diventerà un adattatore. Ciascun adattatore elenca le sole richieste che può inviare, e un test verifica che siano
di lettura. Se un protocollo obbliga a scrivere per leggere, non si supporta.

**Altre schede.** `Display.cpp` presume 320×240 e tre pulsanti. Prima di promettere altri modelli bisogna provarli.

## Privacy e sicurezza

Dati da proteggere, minacce, cancellazione e aggiornamenti: [privacy-security.md](privacy-security.md).
