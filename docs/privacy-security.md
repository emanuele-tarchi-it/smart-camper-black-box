# Privacy e sicurezza

La colonna "Oggi" descrive il codice in `main`. Le risposte proposte sono **progetto**, non codice esistente.

## Che cosa proteggiamo

| Classe | Dati |
|---|---|
| Sensibile | posizioni con orario, tracciati, casa, foto, documenti, contatti |
| Privata | energia, spese, rifornimenti, profilo |
| Pubblica | solo ciò che è stato donato |

## Minacce

| Minaccia | Oggi | Risposta proposta |
|---|---|---|
| Furto della microSD | il diario è **sempre cifrato** e il M5Stack non può rileggerlo: [m3-privacy.md](m3-privacy.md). Si vedono solo quanti eventi ci sono e la dimensione del file | invariato |
| Furto del dispositivo | l'odometro è leggibile; la posizione attuale è sul display | avvio con dati recenti nascosti, a scelta; niente chiave privata a bordo |
| Backup o esportazione finiti altrove | l'app che esporta è in revisione | solo su richiesta esplicita; CSV, GPX e JSON sono leggibili da tutti |
| Vendita o prestito | nessun comando di cancellazione | "cancella tutto" su dispositivo e scheda |
| Aggiornamento falso | si installa via USB ciò che si vuole | versioni firmate e impronte pubblicate; l'app verifica prima di installare |
| File ricevuto da altri, costruito male | non se ne leggono | limiti di dimensione, percorsi controllati, test con file rovinati |
| Bluetooth: qualcuno si finge il BMS | possibile, il collegamento non è autenticato: dati falsi sul display | avviso se cambia l'indirizzo; nessuna decisione automatica basata sul BMS |
| Radio LoRa intercettata | non c'è radio LoRa | nulla in trasmissione di norma: [lora-mesh.md](lora-mesh.md) |
| Foto con posizione, targhe, volti | non ci sono foto | pulizia e revisione prima di donare: [community-poi.md](community-poi.md) |
| Log inviato per aiuto | senza posizioni, senza indirizzi interi | invariato, controllato in CI |

## Cancellare davvero

Su una microSD cancellare o sovrascrivere un file **non garantisce** che sparisca: la memoria flash sposta i dati per usurarsi in
modo uniforme. Il modo affidabile è che i dati siano **cifrati dall'inizio** e che si distrugga la chiave. Per dati scritti in
chiaro resta la distruzione fisica della scheda. L'interfaccia deve dirlo.

C'è anche un attrito con M3: il diario è a sola aggiunta, quindi non può dimenticare una singola sosta. Servirà una
"riscrittura" fatta dall'app, che crea un file nuovo senza le righe scelte.

## Aggiornamenti firmati, non dispositivi chiusi

L'ESP32 può accettare solo firmware firmato, ma dalla [documentazione Espressif](https://docs.espressif.com/projects/esp-idf/en/v6.1.1/esp32/security/secure-boot-v2.html)
la versione attuale del meccanismo richiede chip dalla revisione 3.0 e scrive l'impronta della chiave in memoria non
riscrivibile. Attivarla toglierebbe a chi lo possiede la libertà di modificare il proprio dispositivo.
**Raccomandazione:** non usarla. Firmare le versioni pubblicate e far controllare la firma all'app, lasciando sempre
possibile installare un firmware proprio, con un avviso.

Oggi lo schema della memoria (`huge_app`) non prevede aggiornamenti senza cavo. Cambiarlo richiede di decidere se continuare a
sostenere i Core Basic da 4 MB.

## Permessi minimi

- Dispositivo: Bluetooth solo verso il BMS, GPS in sola ricezione, Wi-Fi spento.
- App: accesso ai soli file scelti. Nessuna rete, salvo una funzione che la richiede e lo dice.
