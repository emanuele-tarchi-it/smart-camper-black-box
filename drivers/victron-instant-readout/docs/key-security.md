# La chiave Instant Readout

Sono 32 cifre esadecimali, diverse per ogni dispositivo. Permette di **leggere** i valori trasmessi. Dai documenti consultati non
risulta che permetta di collegarsi o comandare: per quello serve il PIN. Resta un dato da proteggere, perché chi l'ha, stando
vicino, sa se il camper è in uso.

## Recuperarla

1. Apri VictronConnect e collegati al dispositivo.
2. Impostazioni → tre puntini → *Product info*.
3. Attiva *Instant readout via Bluetooth*, spento di fabbrica.
4. In *Instant readout details* premi *Show*: compaiono indirizzo e chiave.
5. Copia **solo la chiave** in VanLibre. Niente schermate: contengono chiave e indirizzo insieme. Poi svuota gli appunti.

## Cambiarla

Secondo il documento Victron, il dispositivo **dovrebbe** generare una chiave nuova quando si cambia il PIN. Quindi, se pensi che
la chiave sia uscita: cambia il PIN, associa di nuovo i tuoi telefoni, recupera la chiave nuova. Sull'Orion e sullo shunt di
Emanuele è **da verificare**.

## Se si perde

- **Persa da VanLibre:** si ricopia da VictronConnect. Sul dispositivo non cambia nulla.
- **Perso il PIN:** si riporta a `000000` con il PUK, scritto di solito sull'etichetta del prodotto. Poi va cambiato, e la chiave
  va riletta. La procedura per l'Orion non è nell'elenco della pagina consultata: fotografa ora le etichette e conserva le foto
  in privato.
- **Persi PIN e PUK:** bisogna rivolgersi al rivenditore.
- Annunci registrati con la chiave vecchia non si leggono con quella nuova.

## Dove può stare

| Luogo | Consentito |
|---|---|
| Memoria protetta del dispositivo che legge | sì |
| Cloud, log, porta seriale, `.scbb`, notifiche, schermate, repository, Issue, messaggi | **mai** |

Che cosa fa già il codice:
- la chiave entra e non esce: non esistono funzioni per copiarla, leggerla o stamparla, e viene cancellata dalla memoria;
- la libreria non conosce l'indirizzo del dispositivo e i suoi testi per i log sono fissi;
- lo strumento di prova la chiede senza mostrarla e rifiuta gli argomenti, che finirebbero nella cronologia;
- la CI cerca nella cartella stringhe che somigliano a chiavi.

Nel firmware M5Stack ci sono inserimento dal cavo USB e salvataggio permanente: [victron.md](../../../docs/victron.md). Resta **solo
progettata** l'esclusione dall'esportazione `.scbb` con un test dedicato.

### Decisione da confermare: M5Stack

Il firmware realizza l'opzione **B**, con avviso prima dell'inserimento e comando per dimenticare: è l'unica con cui il M5Stack mostra
Victron da solo. Finché non si inserisce una chiave non viene salvato nulla.

L'ESP32 non ha una cassaforte come il telefono: ciò che salva si può leggere collegando un cavo.

| Opzione | Pro | Contro |
|---|---|---|
| A. Chiave solo sul telefono, protetta dal Keystore | la più sicura | lo schermo dell'M5Stack non mostra Victron da solo |
| B. Sull'M5Stack in chiaro, con avviso e comando "dimentica" | funziona da solo | chi prende l'M5Stack legge la chiave |
| C. Sull'M5Stack con la memoria cifrata dell'ESP32 | protetta anche da chi ha il cavo | modifica permanente del chip, limita la libertà di riprogrammarlo |

**Raccomandazione:** B per chi vuole i valori sul display e accetta il rischio, che è limitato alla lettura; A quando esisterà nell'app. C
contrasta con l'idea di hardware libero. Decide Emanuele.

## Se la chiave è sbagliata

- Primo byte diverso: `WrongKey`. Il documento Victron suggerisce di buttare la chiave. Noi **non** la cancelliamo da soli, perché
  basterebbe un annuncio falso per farcela perdere.
- Primo byte uguale ma resto errato, per esempio un errore di copiatura: il controllo Victron non se ne accorge. Per questo servono
  tre annunci coerenti prima di mostrare un valore.
