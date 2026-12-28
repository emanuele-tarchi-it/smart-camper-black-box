<div align="center">

<img src="assets/scbb-logo.webp" alt="SCBB — Smart Camper Black Box" width="720">

# Smart Camper Black Box

### Ideato e creato da Emanuele Tarchi

**Un computer di bordo open source per camper che non sono nati “smart”.**

Batteria servizi sempre sotto controllo, viaggi registrati come un diario,
chilometri, soste e rifornimenti ricordati senza trasformare ogni fermata
in un lavoro d’ufficio.

![Status](https://img.shields.io/badge/Status-prototype%20%E2%80%94%20M1%20tested%20on%20hardware-green)
![Platform](https://img.shields.io/badge/Platform-M5Stack%20Core%20Basic%20%28ESP32%29-orange)
![Framework](https://img.shields.io/badge/Framework-Arduino%20%2F%20PlatformIO-blue)
[![License: GPL-3.0-or-later](https://img.shields.io/badge/License-GPL--3.0--or--later-blue.svg)](LICENSE)

> **Stato attuale:** M1 e M1b sono state provate a dicembre 2026 su un M5Stack
> Core Basic e un BMS JBD reale; M2 e M3 solo da fermo, con un Module GPS
> NEO-M8N e, per M3, un diario di prova. Esiti e limiti:
> [M1](docs/m1-hardware-results.md), [M1b](docs/m1b-hardware-results.md),
> [M2](docs/m2-hardware-results.md), [M3](docs/m3-hardware-results.md).

</div>

---

## Perché esiste

Smart Camper Black Box nasce su un **Fiat Ducato 2.5D Pilote R380 del 1989**:
un camper mansardato, meccanico, onesto, senza centraline moderne e senza
alcuna intenzione di fingere di essere un veicolo connesso.

L’idea è semplice:

> aggiungere memoria e consapevolezza al camper, senza togliergli carattere
> e senza consegnare i dati del viaggio a un cloud.

Il progetto legge via Bluetooth il BMS della batteria servizi e, nelle
milestone successive, userà il GPS per costruire un diario locale dei viaggi:
partenze, arrivi, soste, pernottamenti, chilometri e rifornimenti.

Il diario è cifrato e il dispositivo può soltanto scriverlo: si leggerà con il
codice di recupero in una futura app, che oggi non esiste ancora.

Se fai gasolio e non hai voglia di inserire subito litri e costo, nessun
problema: l’evento viene salvato come **rifornimento da completare**. I dati
si aggiungono dopo, con calma, magari la sera in cellula.

## Stato del progetto

> [!IMPORTANT]
> Smart Camper Black Box è un progetto in sviluppo attivo.
> M1 e M1b sono state provate su **un** M5Stack Core Basic e **un** BMS JBD
> reale: ricerca, collegamento, schermate Batteria e Celle, corrente in carica
> (M1) e in scarica (M1b), ricollegamento automatico (M1b).
> Gli avvisi di protezione e MOS non sono ancora stati osservati su hardware.
> M2 è stata provata **da fermo** con **un** Module GPS NEO-M8N: ricerca dei
> satelliti, posizione trovata, odometro conservato dopo lo spegnimento. Una
> notte da fermo aveva però aggiunto circa 800 m inesistenti: la correzione è
> unita e ha superato una notte intera da fermo.
> Restano da provare la guida, un percorso noto, una
> galleria, le soste reali e l'alimentazione definitiva.
> M3 è stata provata **da fermo** con **una** microSD: attivazione, riavvio e
> scrittura cifrata. **Non usarla ancora per viaggi veri:** nessuna app legge
> questo diario, né su iPhone né su Android.
> M4 è stata provata **solo in parte**: il M5Stack legge l’elenco dei distributori
> e ne mostra il numero. La domanda dopo una sosta su strada non è ancora provata.
> M5 non è iniziata.
> Dettagli: [M1](docs/m1-hardware-results.md), [M1b](docs/m1b-hardware-results.md),
> [M2](docs/m2-hardware-results.md), [M3](docs/m3-hardware-results.md),
> [M4](docs/m4-fuel-stations.md#prova-sul-m5stack).

| Milestone | Contenuto | Stato |
|---|---|---|
| **M1** | Lettura BLE del BMS JBD/Xiaoxiang e display batteria/celle | 🟢 Provata su un Core Basic e un BMS JBD reale |
| **M1b** | Allarmi sul display, riconnessione robusta, rifinitura interfaccia | 🟢 Provata su un Core Basic e un BMS JBD reale; avvisi di protezione non osservati |
| **M2** | GPS, velocità, distanza e contachilometri stimato | 🟢 Provata da fermo con un Module GPS NEO-M8N. Correzione della deriva e ora italiana unite: superata una notte intera alla finestra. Guida, gallerie e ora legale non provate. Il GPS è attivo solo nell'ambiente `m5stack-core-gps` o indicando il pin |
| **M3** | Diario cifrato, in sola scrittura, di viaggi, soste e rifornimenti pendenti su microSD | 🟡 Attivazione, riavvio e scrittura cifrata provati da fermo con un diario di prova. Viaggi reali non provati. L'app per leggerlo non esiste, né per Android né per iPhone |
| **M4** | Rilevamento sosta vicino a un distributore | 🟡 In revisione, non unita. Convertitore da OpenStreetMap provato davvero; sul M5Stack provati la lettura dell’elenco e il numero sul display. **Domanda dopo una sosta su strada non ancora provata** |
| **M5** | App per leggere il diario, completare i dati ed esportarli | ⚪ Pianificata |

Direzione, gate e idee da non fare: **[ROADMAP.md](ROADMAP.md)**.

## Cosa fa la M1

La prima milestone è una fetta verticale completa, non una schermata simulata:

- cerca il BMS JBD/Xiaoxiang via Bluetooth LE;
- invia soltanto richieste di lettura;
- ricompone le notifiche BLE frammentate;
- valida header, lunghezza, checksum e footer dei frame;
- mostra sul display M5Stack:
  - percentuale di carica;
  - ampere-ora residui e capacità totale;
  - tensione della batteria;
  - corrente con segno;
  - potenza;
  - temperatura;
  - stato di carica, scarica o riposo;
  - tensioni delle singole celle e differenza min/max;
  - stato della connessione e età dell’ultimo dato;
- gestisce timeout, disconnessione e riconnessione;
- produce un log seriale diagnostico con frame grezzi e valori decodificati;
- include test nativi del parser, anche per frame troncati o corrotti.

### Sola lettura, per scelta

Smart Camper Black Box **non modifica le impostazioni del BMS**.

Non scrive parametri, non cambia protezioni, non attiva o disattiva MOSFET,
non entra in factory mode. Osserva e registra: le decisioni restano
all’essere umano e le protezioni restano al BMS.

## Hardware

Configurazione di riferimento:

- **M5Stack Core Basic** originale;
  - ESP32 classico;
  - display 320×240;
  - tre pulsanti fisici;
  - Bluetooth LE e Wi-Fi;
  - slot microSD.
- **Batteria servizi LiFePO4** con BMS JBD/Xiaoxiang Bluetooth.
- **M5Stack Module GPS** (NEO-M8N) da M2, facoltativo.
- Alimentazione camper **12 V → 5 V** stabile e protetta da fusibile.

I pulsanti fisici non sono un ripiego nostalgico: in un camper sono più
sicuri e immediati di un touchscreen, soprattutto con sole, vibrazioni e
mani non perfettamente pulite.

## Principi del progetto

### Local-first

Il diario dei viaggi deve vivere sul dispositivo e sulla microSD.
Nessun account obbligatorio, nessun cloud necessario, nessuna telemetria
nascosta.

### Registra subito, completa dopo

Un rifornimento, una sosta o un pernottamento vengono salvati quando
accadono. Litri, costo, note e chilometri reali possono essere completati
in un secondo momento.

### Onestà tecnica

Ogni milestone distingue chiaramente:

- cosa compila;
- cosa è stato testato automaticamente;
- cosa è stato provato sull’hardware;
- cosa è ancora un’ipotesi.

Niente “funziona” scritto prima che il camper lo abbia confermato.

### Costruito per durare

Il codice è organizzato per milestone, con parser e logica separati
dall’interfaccia e test automatici sulle parti critiche. L’obiettivo non è
fare una demo brillante per una settimana, ma uno strumento affidabile per
anni di viaggi.

## Documentazione

- [Prova di M1 sul M5Stack e sul BMS reale](docs/m1-hardware-test.md): dal Mac, passo per passo, con i sintomi più comuni
- [Limiti e dettagli tecnici di M1](docs/m1-technical-notes.md)
- [Protocollo del BMS JBD, fonti e incertezze](docs/bms-jbd-protocol.md)
- [GPS e odometro (M2)](docs/m2-gps-odometer.md)
- [Diario di viaggio e rifornimenti (M3)](docs/m3-trip-diary.md)
- [Cifratura del diario, codice di recupero e lettura futura (M3)](docs/m3-privacy.md)
- [Distributori (M4)](docs/m4-fuel-stations.md) e [decisioni aperte](docs/decisions.md)
- [Architettura](docs/architecture.md) e [roadmap con lo stato di ogni milestone](docs/roadmap.md)

**La visione**

- **[VISION.md](VISION.md)**: perché esiste SCBB, per chi è, che cosa non diventerà
- [Manifesto](docs/manifesto.md), in una pagina, e [decisioni sulla visione](docs/vision-decisions.md)
- [Formato aperto `.scbb`](docs/scbb-format.md), [logbook energia](docs/energy-logbook.md),
  [POI collaborativi](docs/community-poi.md), [LoRa mesh](docs/lora-mesh.md): progetti, non ancora codice
- [Privacy e sicurezza](docs/privacy-security.md), [hardware](docs/hardware/README.md), [milestone](docs/milestones/README.md),
  [esempi sintetici](examples/README.md), [struttura del repository](docs/repository-structure.md)
- [Quanto M1-M4 seguono già la visione](docs/vision-alignment.md)

## Compilazione e test

Il progetto usa **PlatformIO** con framework Arduino.

```bash
# Test nativi del parser
pio test -e native

# Compilazione firmware
pio run -e m5stack-core

# Caricamento sul M5Stack
pio run -e m5stack-core -t upload

# Log seriale
pio device monitor
```

Prima della prova sul camper (guida passo per passo anche
[da Windows](docs/m1-hardware-test-windows.md)):

1. chiudere l’app BMS sul telefono;
2. disattivare temporaneamente il Bluetooth del telefono;
3. collegare il M5Stack al computer;
4. caricare il firmware;
5. salvare il log seriale;
6. confrontare i valori con quelli dell’app.

Il BMS accetta una sola connessione Bluetooth alla volta: se l’app del
telefono è collegata, Smart Camper Black Box non potrà leggere i dati.

## Roadmap

### M1 — Batteria reale sul display

Lettura BMS, schermata principale, schermata celle, log diagnostico e test.

### M1b — Robustezza

Allarmi e protezioni visibili sul display, gestione più raffinata della
riconnessione e rifinitura dell’interfaccia.

### M2 — GPS e chilometri

Posizione, velocità, distanza percorsa e contachilometri stimato a partire
da un valore iniziale inserito manualmente, con correzioni periodiche.

### M3 — Diario di viaggio

Viaggi, soste, pernottamenti e rifornimenti salvati su microSD.
I rifornimenti incompleti restano in attesa senza bloccare il viaggio.
Il M5Stack scrive righe cifrate e non può rileggerle: nessun PIN da ricordare.

### M4 — “Hai fatto rifornimento?”

Riconoscimento di una sosta vicino a un distributore e domanda discreta
all’utente, con protezioni contro i falsi positivi. L’elenco dei distributori è
un file separato sulla microSD, con dati © OpenStreetMap contributors, licenza ODbL.

### M5 — App ed esportazione

App per leggere il diario con il codice di recupero, completare i dati ed esportarli,
mantenendo il funzionamento locale come modalità principale.

## Sicurezza e limiti

Smart Camper Black Box è un progetto amatoriale open source, non un
dispositivo certificato e non un sostituto delle protezioni del BMS,
degli strumenti del veicolo o del buon senso.

Prima di installarlo in modo permanente:

- verificare polarità e qualità dell’alimentazione 12 V → 5 V;
- proteggere il circuito con un fusibile adeguato;
- evitare cavi esposti, vibrazioni e punti di sfregamento;
- non interagire con il dispositivo durante la guida;
- confrontare le letture con l’app del BMS e, se necessario, con un
  multimetro.

## Contribuire

Segnalazioni, prove su altri BMS JBD, miglioramenti al parser, idee per
l’interfaccia e documentazione sono benvenuti.

Se provi il progetto sul tuo camper, le informazioni più utili sono:

- modello del BMS;
- modello M5Stack;
- log seriale;
- valori mostrati dall’app ufficiale o da un’app di terze parti;
- eventuali frame grezzi, rimuovendo dati personali e identificativi
  non necessari.

## Autore

**Smart Camper Black Box è stato ideato e creato da Emanuele Tarchi**,
a partire dal suo Pilote R380 del 1989 e dal desiderio di dare una memoria
digitale a un camper analogico.

Il progetto è sviluppato con assistenza AI per parti di implementazione e
revisione; requisiti, scelte progettuali, integrazione hardware, prove sul
camper e direzione del progetto sono di Emanuele.

## Licenza

Smart Camper Black Box è software libero, distribuito con licenza
**GNU General Public License v3.0 or later**.

Puoi usarlo, studiarlo, modificarlo e ridistribuirlo. Se distribuisci una
versione modificata, devi mantenere disponibili i sorgenti con la stessa
licenza.

Copyright © 2026 Emanuele Tarchi.

Vedi il file [`LICENSE`](LICENSE) per il testo completo.

---

<div align="center">

```text
        ________________________________________________
       /                                                \
      |   La strada la fa il camper.                     |
      |   La memoria, da oggi, la tiene SCBB.            |
       \________________________________________________/
                              \ |
                               \| 
                            .--(_)--.
                           /  _____  \
                          |  |     |  |
                          |  |_____|  |
                           \_________/
```

**SCBB — Smart Camper Black Box**

</div>
