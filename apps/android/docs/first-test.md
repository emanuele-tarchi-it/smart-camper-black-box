# Prima prova su un telefono

Circa mezz'ora, a camper fermo. **Dopo** la prova M1 sul M5Stack, che resta la priorità. Non partire per un viaggio con questa bozza
come unico diario.

## Prima

1. Installa l'APK ([istruzioni](../README.md#installare-lapk-di-prova)).
2. Spegni o scollega il M5Stack e chiudi l'app originale del BMS: la batteria accetta un collegamento alla volta.

## Batteria

| Passo | Atteso |
|---|---|
| *Batteria* → *Cerca BMS* | compare il tuo BMS. Se non c'è, *Mostra tutti gli apparecchi vicini* |
| *Collega* | entro 20 secondi arrivano i dati |
| Scollega, apri l'app originale, confronta | tensione, carica e Ah coincidono; la corrente ha lo stesso verso |
| Ricollega SCBB, allontanati finché cade | *Dati vecchi*, poi *Riprovo tra poco* |
| Torna vicino | si ricollega da solo |
| Schermo spento dieci minuti | alla riapertura i dati sono freschi e l'energia ha una copertura vicina al 100% |

## GPS e diario

| Passo | Atteso |
|---|---|
| *Viaggio* → *Avvia viaggio*, all'aperto, fermo 15 minuti | *GPS attivo*, zero o pochi metri, una sosta candidata dopo 5 minuti |
| Cammina per un tratto noto, a passo svelto | la distanza somiglia a quella vera. Sotto 3 km/h non conta |
| *Ho fatto rifornimento*, poi completalo con numeri inventati | sparisce da *Da completare* |
| Ferma il viaggio dalla notifica | l'app non registra più |
| *Diario* → *Esporta*, cifrato, poi *Scegli un file* e riaprilo | con la passphrase si vede il viaggio, con una sbagliata no |

## Che cosa mandare

*Privacy* → *Copia il log*, modello del telefono e versione di Android. Rileggi prima di pubblicare. **Non** mandare il file
`.scbb`, posizioni o schermate della ricerca con nomi di altri apparecchi.

Se qualcosa va storto disinstalla l'app: nel BMS non cambia nulla, perché l'app sa solo leggere.
