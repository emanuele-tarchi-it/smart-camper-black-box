# Victron Instant Readout: come funziona

Un dispositivo Victron ripete via Bluetooth un piccolo annuncio cifrato con i suoi valori. Chi ha la chiave li legge, senza
collegarsi e senza PIN. È lo stesso meccanismo con cui VictronConnect mostra i dati nell'elenco dei dispositivi.

## Tre livelli di certezza

**V** = documentato da Victron. **C** = noto dalla community, non scritto da Victron nel documento. **?** = incerto o da provare.

### L'annuncio

Dati del produttore, nell'ordine in cui arrivano:

| Byte | Contenuto | Fonte |
|---|---|---|
| 0-1 | `E1 02`: Victron Energy | registro Bluetooth SIG |
| 2 | `10`: annuncio di prodotto. Altri valori non sono Instant Readout | V |
| 3 | varia tra i dispositivi (`00`, `02`) | **?** ignorato |
| 4-5 | codice del modello, byte basso per primo | C, più implementazioni concordi |
| 6 | tipo di record | V |
| 7-8 | contatore, byte basso per primo | V |
| 9 | primo byte della chiave | V |
| 10… | valori cifrati, al massimo 16 byte per i record gestiti | V |

La community descrive i primi byte in modi diversi: un post del 2023 li interpreta spostati di uno. Abbiamo seguito
l'interpretazione che dà codici di modello esistenti.

### La cifratura

| Punto | Fonte |
|---|---|
| AES-128 in modalità CTR; il contatore dell'annuncio fa da nonce | V |
| Il nonce va nei primi due byte del blocco, byte basso per primo | C, confermato da più implementazioni |
| Oltre i 16 byte le descrizioni non coincidono | **?** leggiamo solo il primo blocco |
| Il primo byte della chiave serve a capire se è quella giusta | V |

**Limite importante:** non c'è una firma. Chi è vicino può trasmettere annunci falsi, e uno vecchio può essere ripetuto. I
valori vanno bene per informare, **mai** per comandare qualcosa.

### I campi

Il documento assegna a ogni campo posizione, unità e un valore "non disponibile". Il codice usa la stessa numerazione dei bit,
così si confronta riga per riga: `readBatteryMonitor`, `readDcDc`, `readSolar`, `readAcCharger` in
`lib/victron_ble/InstantReadout.cpp`.

- I record possono allungarsi in futuro ma non cambiare (V): il resto si ignora.
- Un campo mancante o "non disponibile" resta **sconosciuto**, mai zero.
- I codici di stato, errore, allarme e spegnimento vengono dal protocollo **VE.Direct 3.32** di Victron. Che siano gli stessi
  dell'Instant Readout è molto probabile, perché il documento cita gli stessi registri, ma va visto sul campo (**?**).
- Un codice che non conosciamo si conserva com'è.

## Differenze tra dispositivi

**SmartShunt e BMV.** Sono i più completi. L'ingresso ausiliario trasmette una sola cosa alla volta: batteria motore, punto
medio o temperatura, secondo l'impostazione. Nessuno stato di carica: uno shunt misura, non carica. Il documento non dice il
segno della corrente (**?**): assumiamo positivo = carica, da confermare nella prova.

**Orion-Tr Smart.**
- Il record contiene solo tensioni, stato, errore e motivo di spegnimento (V). **Non ha correnti.** VanLibre lascia corrente e
  potenza sconosciute e non le ricava dai 30 A di targa.
- Da spento non misura l'uscita, e il manuale Victron dice che il valore appare come trattini (V).
- Il manuale consultato non cita una porta VE.Direct, e più utenti ne lamentano l'assenza (C). Per la corrente serve uno shunt,
  oppure si osserva la corrente netta del BMS.

**MPPT.** La corrente può essere negativa quando un carico è collegato al regolatore (V). Non tutti i modelli hanno l'uscita carichi.

**Blue Smart.** Per l'IP22 serve il firmware 3.61 o successivo (V). Nel documento del 2022 il formato è indicato come ancora da
definire: la lettura è marcata `Provisional`.

**Distanza e compatibilità.** Dipendono dal dispositivo e da dove è montato. La tabella ufficiale è nel manuale VictronConnect,
al capitolo sull'Instant Readout.

## Che cosa non sappiamo ancora

| Domanda | Come si risponde |
|---|---|
| Ogni quanto cambia il contatore? | prova reale. Per ora un dato è "vecchio" dopo 10 secondi: valore provvisorio |
| Il contatore cambia anche se i valori restano uguali? | se no, un Orion spento sembrerebbe "vecchio" pur trasmettendo |
| VictronConnect collegato blocca gli annunci? | un progetto della community dice di sì |
| Lo SmartShunt 300 A si comporta come il 500 A? | prova reale. È un modello più recente del documento; la cattura della community confrontata era di un 500 A |
| Funziona insieme alla lettura del BMS JBD? | dopo M1, su ESP32 |
| Esiste una versione del documento più recente del 2022? | non trovata |

## Condizioni d'uso

- Il documento è stato pubblicato nel forum ufficiale da un membro di Victron, per l'integrazione con prodotti di terzi.
- **Non abbiamo trovato una licenza esplicita**, né una promessa che il formato resti stabile. La pagina open source di Victron
  dice che le informazioni sono fornite così come sono, senza garanzia.
- Per questo il documento **non è copiato** nella repo: c'è solo il collegamento. Il codice è scritto da zero a partire dai fatti
  descritti lì, senza prendere codice da altri progetti.
- Prima di una distribuzione ampia conviene **chiedere conferma a Victron** nel forum. Questa pagina non è un parere legale.

| Progetto consultato per confronto | Licenza |
|---|---|
| [keshavdv/victron-ble](https://github.com/keshavdv/victron-ble) | Unlicense |
| [Fabian-Schmidt/esphome-victron_ble](https://github.com/Fabian-Schmidt/esphome-victron_ble) | GPL-3.0 |
| [chrisj7903/Read-Victron-advertised-data](https://github.com/chrisj7903/Read-Victron-advertised-data) | MIT |

## Fonti ufficiali

Consultate il 22 dicembre 2026.

1. [Extra Manufacturer Data, 14/12/2022](https://communityarchive.victronenergy.com/storage/attachments/extra-manufacturer-data-2022-12-14.pdf):
   record, campi, cifratura. SHA-256 della copia letta: `ddb8234c73ab5be552e7c6424b119546e38291b654ed3b8c4ee005f3b9279c03`
2. [Post di Victron che lo pubblica](https://communityarchive.victronenergy.com/questions/187303/victron-bluetooth-advertising-protocol.html), 18/02/2023
3. [Protocollo VE.Direct 3.32](https://www.victronenergy.nl/upload/documents/VE.Direct-Protocol-3.32.pdf): codici di stato, errore, allarme
4. [Manuale Orion-Tr Smart non isolato, VictronConnect](https://www.victronenergy.com/media/pg/Orion-Tr_Smart_DC-DC_Charger_-_Non-Isolated/en/victronconnect---orion-smart-dc-dc-charger.html)
5. [Manuale Blue Smart IP22, Instant Readout](https://victronenergy.com/media/pg/Blue_Smart_IP22_Charger_120V_manual/en/monitoring/instant-readout.html)
6. [Manuale VictronConnect](https://www.victronenergy.com/upload/documents/VictronConnect_app/8778-VictronConnect_app-pdf-en.pdf): Instant Readout e
   compatibilità; [PIN e PUK](https://www.victronenergy.com/media/pg/VictronConnect_app/en/connecting.html)
7. [Pagina open source di Victron](https://www.victronenergy.com/live/open_source:start)
