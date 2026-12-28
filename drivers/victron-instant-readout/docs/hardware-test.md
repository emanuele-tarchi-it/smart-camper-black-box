# Prova su hardware reale

**Stato: da fare.** Il modo più semplice è con il firmware del M5Stack: [victron.md](../../../docs/victron.md). La parte A qui sotto è
l'alternativa senza M5Stack.

 Impianto di Emanuele: Orion-Tr Smart 30 A, **SmartShunt 300 A** (Bluetooth e VE.Direct), batteria
LiFePO4 320 Ah con BMS JBD.

Si legge soltanto. Non si cambia nessuna impostazione, tranne attivare l'Instant Readout, che è un'operazione fatta da te in
VictronConnect. Niente misure con strumenti sui cavi di potenza: bastano i valori delle app. **Nessuno usa telefono o computer
mentre guida.**

## Prima: identificare

| Da annotare in privato | Perché |
|---|---|
| Sigla completa dell'Orion: isolato o no | cambia il codice del modello |
| Versioni firmware di SmartShunt e Orion | alcune funzioni dipendono dalla versione |
| Che cosa è collegato all'ingresso ausiliario dello SmartShunt | trasmette una cosa sola: batteria motore, punto medio o temperatura |
| Dove è montato lo shunt | per capire che cosa vede rispetto al BMS |

## A. Leggere un annuncio, senza scrivere firmware

1. Attiva l'Instant Readout e recupera la chiave ([istruzioni](key-security.md)).
2. **Scollega** VictronConnect dal dispositivo: collegato, potrebbe non trasmettere.
3. Con un'app che mostra gli annunci Bluetooth, per esempio nRF Connect, copia i dati del produttore che iniziano con `10`,
   da almeno tre annunci diversi.
4. Sul Mac: `make decode_advert`, poi `./decode_advert`. Scrivi la chiave quando la chiede, poi incolla gli annunci.

**Superata se** compaiono valori sensati. Se esce "chiave diversa" o "valori impossibili", rileggi la chiave. Per il Blue Smart o
un modello non previsto, annota solo il messaggio.

## B. Confrontare

Nell'elenco dispositivi VictronConnect usa gli stessi annunci, senza collegarsi: è il confronto migliore. Il BMS accetta un
collegamento alla volta, quindi va letto subito prima o subito dopo.

| Situazione | VanLibre | VictronConnect | BMS | Atteso |
|---|---|---|---|---|
| Camper fermo, tutto spento | | | | tensioni vicine, corrente quasi zero |
| Luci e frigo accesi | | | | corrente **negativa** su shunt e BMS |
| Motore acceso **da fermo**, all'aperto, Orion in carica | | | | stato bulk, ingresso intorno a 14 V, corrente positiva |
| Motore spento, dopo un minuto | | | | motivo di spegnimento, uscita non disponibile |
| VictronConnect collegato | | | | si interrompe o no? |

| Confronto | Tolleranza proposta |
|---|---|
| VanLibre e VictronConnect, stesso istante | ultima cifra, se la corrente è stabile |
| Shunt e BMS, tensione | 0,1 V a riposo; sotto carico la caduta sui cavi conta |
| Shunt e BMS, corrente | stesso segno; differenze spiegabili con ciò che sta a monte dello shunt |
| Shunt e BMS, carica | possono divergere: sono due stime |

Le tolleranze sono ipotesi iniziali. Una differenza va capita, non corretta con un fattore.

## C. Nel tempo

Dieci minuti di annunci: ogni quanto cambiano, che cosa succede allontanandosi, dopo quanto il dato è davvero vecchio.

## D. PIN, facoltativa

Solo con PIN e PUK a portata di mano: cambia il PIN e controlla se la chiave cambia.

## Che cosa condividere

Modello, versione firmware, valori della tabella, messaggi dello strumento. **Mai** chiave, indirizzo Bluetooth, numero di serie,
PIN, PUK, nome personalizzato, annunci grezzi o schermate dei dettagli. Gli annunci grezzi, insieme alla chiave, svelano i valori
anche in futuro.

Un dispositivo diventa `VerifiedOnHardware` solo con A e B superate, e solo per quel modello e firmware.
