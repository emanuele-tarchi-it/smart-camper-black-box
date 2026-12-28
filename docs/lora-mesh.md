# LoRa mesh: valutazione

**Stato: studio. Nessun hardware provato, nessun codice.** È un modulo opzionale: SCBB funziona senza.

## A che cosa serve

Messaggi brevi tra camper dove il telefono non prende: "ci fermiamo alla prossima area", "scarico guasto", "tutto bene".
**Deciso:** messaggi brevi, convoglio e avvisi locali. Niente database di POI e niente SOS presentato come sostituto del 112.
L'identità di chi scrive non è garantita, e l'interfaccia deve dirlo.

Non serve a chiamare, inviare foto o sostituire Internet.

## Costruire o collegarsi

| Opzione | Pro | Contro |
|---|---|---|
| **A. Un nodo Meshtastic separato, collegato a SCBB** | rete e app già esistenti; radio gestita da chi se ne occupa; SCBB resta semplice | un secondo dispositivo |
| B. Meshtastic dentro SCBB | un solo oggetto | due firmware grandi in un ESP32 con poca memoria; aggiornamenti difficili |
| C. Protocollo nostro | libertà totale | isola i camperisti SCBB dagli altri: la frammentazione che vogliamo evitare |
| D. MeshCore o altri | alternative da seguire | comunità diverse, da studiare |

**Raccomandazione: A.** Il nodo espone un'[interfaccia documentata](https://meshtastic.org/docs/development/device/client-api/)
via seriale, Bluetooth o rete, la stessa usata dalle app. Con il [modulo seriale in modalità `PROTO`](https://meshtastic.org/docs/configuration/module/serial/)
bastano pochi fili. Il nodo funziona anche da solo, con il telefono.

**Attenzione alla licenza:** le definizioni dei messaggi Meshtastic sono
[GPL-3.0-only](https://jsr.io/@meshtastic/protobufs). SCBB è GPL-3.0-**or-later**: un firmware che le include andrebbe
distribuito nel suo insieme come GPL versione 3. Compatibile, ma da sapere. Un modulo separato limita l'effetto.

## Regole radio: banda 868 MHz

| Voce | Valore | Fonte |
|---|---|---|
| Banda usata da Meshtastic in Europa | 869,4 – 869,65 MHz | [Meshtastic](https://meshtastic.org/docs/configuration/radio/lora) |
| Potenza massima | 500 mW e.r.p. (27 dBm) | [CEPT, allegato 1](https://efis.cept.org/adhoc_grabber.jsp?annex=4) |
| Tempo di trasmissione | al massimo il 10%, oppure ascolto prima di trasmettere con cambio di frequenza | CEPT, come sopra |

- La potenza è quella **irradiata**: un'antenna con più guadagno può far superare il limite.
- Il firmware Meshtastic [smette di trasmettere](https://meshtastic.org/docs/getting-started/initial-config/) quando arriva
  al 10% su un'ora. SCBB non deve mai offrire di disattivarlo.
- Le regole nazionali possono differire, anche tra un Paese e l'altro dello stesso viaggio. La raccomandazione CEPT non è una
  legge: **la situazione italiana va verificata** prima di consigliare un acquisto.
- Servono apparecchi per 868 MHz, non per 915.

### Quanto ci passa

Stima con le impostazioni lunghe predefinite (SF11, 250 kHz), intestazione compresa:

| Messaggio | Tempo in aria | Massimo teorico in un'ora, un solo nodo |
|---|---|---|
| 20 byte | circa 0,5 s | circa 690 |
| 50 byte | circa 0,7 s | circa 500 |
| 200 byte | circa 1,9 s | circa 190 |

Il canale però è **condiviso** e ogni rilancio lo occupa di nuovo. In un'area sosta affollata bisogna usarne una piccola
parte. Quindi: messaggi sì, database di POI no. Un singolo POI può passare, un elenco si scambia con un file.

## Sicurezza: che cosa è vero

La documentazione Meshtastic è chiara sui [propri limiti](https://meshtastic.org/docs/about/overview/encryption/limitations/).

| Si pensa | In realtà |
|---|---|
| "Il canale è cifrato, quindi privato" | Il canale predefinito ha una chiave pubblica, nota a tutti |
| "Nel gruppo so chi scrive" | Chi ha la chiave del gruppo può spacciarsi per un altro membro; le firme recenti aiutano, ma non sempre sono obbligatorie |
| "Nessuno sa che ci sono" | Una trasmissione radio si può ricevere e localizzare, anche senza leggerla |
| "I messaggi diretti sono sicuri" | Molto meglio, ma la prima chiave ricevuta si accetta sulla fiducia. Nel 2025 è stata corretta [una falla](https://nvd.nist.gov/vuln/detail/CVE-2025-53627): serve almeno la versione 2.7.15 |

Per un convoglio: canale con chiave propria casuale, scambiata di persona con un QR, cambiata a ogni viaggio.

**Posizione.** Con le impostazioni iniziali Meshtastic può condividerla con chi usa il canale predefinito, come spiegano i
suoi [consigli di configurazione](https://meshtastic.org/docs/configuration/tips/). SCBB dovrà:

- non passare **mai** la posizione al nodo, salvo un comando esplicito, con destinatario e durata visibili;
- controllare le impostazioni del nodo e avvisare se la sta trasmettendo da sé;
- proporre di default una posizione approssimata.

## Avvisi, abusi, SOS

- **Avvisi locali** ("scarico guasto"): hanno scadenza, appaiono come "ricevuto, non verificato", non entrano nei POI da soli.
- **Spam:** limite per mittente, elenco di silenziati, nessun suono di notte, nessun rilancio automatico da parte di SCBB.
- **SOS:** si può inviare un messaggio "ho bisogno di aiuto" al proprio gruppo. **Non è un soccorso.** Nessuno garantisce che
  arrivi o che qualcuno ascolti. La schermata lo scrive e ricorda il **112**. Un SOS manda la posizione solo dopo una
  conferma.
- In marcia i messaggi non si leggono e non si scrivono: solo un'icona.

## Energia

Un nodo ascolta di continuo. Il consumo dipende dall'apparecchio e va misurato, insieme a quello di SCBB, prima di lasciarlo
acceso per giorni.

## Prima di decidere

1. Due nodi Meshtastic commerciali da 868 MHz, senza SCBB, in un viaggio vero: servono davvero?
2. Verifica delle regole in Italia e nei Paesi visitati.
3. Misura di consumo e portata dentro e fuori dal camper.
4. Solo allora, collegamento in sola lettura: SCBB mostra i messaggi. L'invio viene dopo.
