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
| `lib/gnss` | Frasi NMEA, filtro della distanza, odometro | no |
| `lib/diary` | Diario append-only, viaggi e soste, menu, consumi | no |
| `lib/fuel` | Prototipo M4: ricerca del distributore e domanda. Non ancora nel firmware | no |
| `lib/common` | CRC e inserimento di numeri | no |
| `src/BmsBleClient` | Bluetooth, task `bms` sul core 0 | sì |
| `src/GpsReceiver` | UART2 in sola ricezione | sì |
| `src/OdometerStore` | Odometro nella memoria interna (NVS) | sì |
| `src/SdDiary` | File del diario su microSD | sì |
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

**Posizione e log:** la posizione appare sul display e, da M3, nel diario sulla microSD. Non viene mai scritta sulla
seriale.

## Controlli automatici

Su ogni PR: ricerca di segreti e dati personali (anche nella cronologia), test nativi, compilazione su Linux e macOS senza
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
| Veicolo | nome, velocità massima plausibile, altezza | velocità in `TrackFilter.cpp` |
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

### Che cosa proteggiamo

| Classe | Dati |
|---|---|
| Sensibile | posizioni con orario, tracciati, casa, foto, documenti, contatti |
| Privata | energia, spese, rifornimenti, profilo |
| Pubblica | solo ciò che è stato donato |

### Minacce

| Minaccia | Oggi | Risposta proposta |
|---|---|---|
| Furto della microSD | da M3 il diario è **in chiaro**, con posizioni e orari | vault cifrato con chiave pubblica: [scbb-format.md](scbb-format.md) |
| Furto del dispositivo | l'odometro è leggibile; la posizione attuale è sul display | avvio con dati recenti nascosti, a scelta; niente chiave privata a bordo |
| Backup o esportazione finiti altrove | non esistono ancora | cifrati di norma; in chiaro solo su scelta esplicita |
| Vendita o prestito | nessun comando di cancellazione | "cancella tutto" su dispositivo e scheda |
| Aggiornamento falso | si installa via USB ciò che si vuole | versioni firmate e impronte pubblicate; l'app verifica prima di installare |
| File ricevuto da altri, costruito male | non se ne leggono | limiti di dimensione, percorsi controllati, test con file rovinati |
| Bluetooth: qualcuno si finge il BMS | possibile, il collegamento non è autenticato: dati falsi sul display | avviso se cambia l'indirizzo; nessuna decisione automatica basata sul BMS |
| Radio LoRa intercettata | non c'è radio LoRa | nulla in trasmissione di norma: [lora-mesh.md](lora-mesh.md) |
| Foto con posizione, targhe, volti | non ci sono foto | pulizia e revisione prima di donare: [community-poi.md](community-poi.md) |
| Log inviato per aiuto | senza posizioni, senza indirizzi interi | invariato, controllato in CI |

### Cancellare davvero

Su una microSD cancellare o sovrascrivere un file **non garantisce** che sparisca: la memoria flash sposta i dati per usurarsi in
modo uniforme. Il modo affidabile è che i dati siano **cifrati dall'inizio** e che si distrugga la chiave. Per dati scritti in
chiaro resta la distruzione fisica della scheda. L'interfaccia deve dirlo.

C'è anche un attrito con M3: il diario è a sola aggiunta, quindi non può dimenticare una singola sosta. Servirà una
"riscrittura" fatta dall'app, che crea un file nuovo senza le righe scelte.

### Aggiornamenti firmati, non dispositivi chiusi

L'ESP32 può accettare solo firmware firmato, ma dalla [documentazione Espressif](https://docs.espressif.com/projects/esp-idf/en/v6.1.1/esp32/security/secure-boot-v2.html)
la versione attuale del meccanismo richiede chip dalla revisione 3.0 e scrive l'impronta della chiave in memoria non
riscrivibile. Attivarla toglierebbe a chi lo possiede la libertà di modificare il proprio dispositivo.
**Raccomandazione:** non usarla. Firmare le versioni pubblicate e far controllare la firma all'app, lasciando sempre
possibile installare un firmware proprio, con un avviso.

Oggi lo schema della memoria (`huge_app`) non prevede aggiornamenti senza cavo. Cambiarlo richiede di decidere se continuare a
sostenere i Core Basic da 4 MB.

### Permessi minimi

- Dispositivo: Bluetooth solo verso il BMS, GPS in sola ricezione, Wi-Fi spento.
- App: accesso ai soli file scelti. Nessuna rete, salvo una funzione che la richiede e lo dice.
