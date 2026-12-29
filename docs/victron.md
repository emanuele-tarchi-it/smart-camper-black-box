# Victron: SmartShunt e Orion-Tr Smart sul display

**Stato, 28 dicembre 2026: provato sul M5Stack con annunci inventati trasmessi via radio. Mai letto un valore da un apparecchio Victron vero:**
serve la sua chiave. [Esito del banco](#esito-del-28-dicembre-2026).

SCBB ascolta gli annunci Bluetooth che i Victron trasmettono da soli (*Instant Readout*) e ne mostra i valori. **Non si collega, non
trasmette, non cambia nulla** sui dispositivi Victron. Nessun cloud, nessun account. Funziona accanto alla lettura del BMS.

VanLibre non è affiliato a Victron Energy. Formato, fonti e incertezze: [instant-readout.md](../drivers/victron-instant-readout/docs/instant-readout.md).

## Che cosa si vede

Pagina `VICTRON`, fra GPS e DIARIO.

| Apparecchio | Valori |
|---|---|
| SmartShunt | carica, tensione, corrente, potenza, allarme |
| Orion-Tr Smart | tensione d'ingresso e d'uscita, stato di carica, errore o motivo di spegnimento. **La corrente non viene trasmessa** |

| Scritta | Significato |
|---|---|
| `CHIAVE ASSENTE` | da inserire, pulsante `MENU` |
| `NON SENTITO` | nessun apparecchio di quel tipo: lontano, spento, o *Instant readout* non attivato |
| `CHIAVE DIVERSA` | sentito un apparecchio di quel tipo, ma la chiave è di un altro o è cambiata |
| `CONTROLLA LA CHIAVE` | la chiave comincia bene ma i valori sono assurdi: copiata male |
| `VERIFICA IN CORSO` | servono tre annunci coerenti prima di mostrare un numero |
| `DATI VECCHI` | nessun annuncio nuovo da 20 secondi |

## Che cosa serve da VictronConnect

Da fare una volta, per ciascun apparecchio, con il telefono vicino:

1. Apri VictronConnect e collegati allo SmartShunt.
2. Impostazioni (ingranaggio) → tre puntini → *Product info*.
3. Attiva *Instant readout via Bluetooth*.
4. In *Instant readout details* premi *Show*: compaiono indirizzo e **chiave**, 32 cifre fra 0-9 e a-f. Serve solo la chiave.
5. Ripeti per l'Orion-Tr Smart: ha una chiave sua.

**La chiave non va in chat, email, Issue, note condivise o schermate.** Si scrive soltanto nel programma qui sotto.

## Inserirla

Servono il computer, il cavo USB e `pip install pyserial`.

1. `python tools/victron_key.py COM3`
2. Sul M5Stack: pagina `VICTRON`, `MENU`, scegli l'apparecchio, `AVANTI`.
3. Scrivi la chiave sul computer, due volte. Non appare mentre la scrivi.
4. Scollega VictronConnect dall'apparecchio: collegato, potrebbe non trasmettere.

Il M5Stack accetta una chiave solo mentre quella schermata è aperta. Non la mostra, non la scrive nel log e non la rimanda indietro.

## Dove resta la chiave

Nella memoria interna del M5Stack, **non protetta**: l'ESP32 non ha una cassaforte, e chi lo prende può leggerla con un cavo. Permette solo di
leggere i valori stando vicino. Non è mai sulla microSD, nel diario o nel log.

`Dimentica le chiavi` la toglie dall'uso, ma una memoria flash può conservarne traccia finché non riusa quello spazio. Per invalidarla davvero
si cambia il PIN in VictronConnect: secondo Victron, il dispositivo genera una chiave nuova (**da verificare**).

## Come convive con il BMS

La radio è una sola. La ricerca e il collegamento del BMS hanno la precedenza; l'ascolto Victron è passivo e occupa fino a 60 ms ogni 100, solo se c'è
una chiave o se la pagina è aperta. Senza chiavi, il comportamento verso il BMS è quello di prima.

## Limiti

- Gli annunci non sono firmati: qualcuno vicino può imitarli. Vanno bene per informare, **mai** per comandare.
- Il segno della corrente è un'ipotesi, positivo = carica: da confrontare con VictronConnect.
- Non ancora gestiti: Orion XS, MPPT e caricatori Blue Smart sul display (il decoder li conosce, la pagina no).
- I valori Victron non finiscono nel diario.

## Prova con gli apparecchi veri

- [ ] Pagina `VICTRON`: SmartShunt passa a `DATI AGGIORNATI`; annota dopo quanto tempo.
- [ ] Tensione, corrente e carica confrontate con l'elenco dispositivi di VictronConnect, nello stesso istante.
- [ ] Un carico acceso: corrente **negativa** su SCBB, come sul BMS.
- [ ] Orion a motore spento: motivo di spegnimento. Poi motore acceso, **da fermo e all'aperto**: stato di carica e tensioni.
- [ ] Dieci minuti: il BMS resta `CONNESSO` e i dati Victron non diventano vecchi.
- [ ] Spento e riacceso: i valori tornano senza reinserire la chiave.

Altri confronti e tolleranze: [hardware-test.md](../drivers/victron-instant-readout/docs/hardware-test.md).

## Banco di prova

L'ambiente `m5stack-core-victron-banco` serve a provare senza apparecchi veri. Aggiunge pulsanti e copia dello schermo dal cavo USB e tiene le chiavi
in uno spazio separato. **Non va usato nel camper:** chiunque abbia il cavo può premere i pulsanti.

### Esito del 28 dicembre 2026

M5Stack Core Basic, modulo GPS, microSD con diario di prova, BMS JBD reale collegato. Annunci trasmessi dal Bluetooth di un PC Windows, con chiave
finta.

| Prova | Esito |
|---|---|
| Chiave inserita dal cavo, salvata, ritrovata dopo un riavvio | sì |
| Valori dello SmartShunt e dell'Orion inventati | uguali a quelli trasmessi, sul log e sul display |
| Apparecchio con un'altra chiave | `CHIAVE DIVERSA`, nessun valore mostrato |
| "Dimentica le chiavi", poi riavvio | chiavi assenti |
| BMS durante l'ascolto | sempre collegato, per i pochi minuti della prova |
| Diario e distributori | 2 righe integre, 22.724 distributori, come prima |
| Chiave nei log | mai |

Windows cambia indirizzo a ogni annuncio, un Victron no: sul banco gli annunci del PC valgono come un solo trasmettitore. La scelta
dell'apparecchio giusto è quindi coperta dai test nativi, non da questa prova.

Si è sentito anche un misuratore di batteria Victron vero, senza poterlo leggere: aggiorna circa una volta al secondo. Con segnale debole ne arrivava
uno ogni 3-20 secondi; per questo l'ascolto è salito a 60 ms ogni 100 e un dato è "vecchio" dopo 20 secondi.

Non provati: valori di un apparecchio vero, inserimento con i pulsanti fisici (sul banco erano simulati), ore di funzionamento continuo.
