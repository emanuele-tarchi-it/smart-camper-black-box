# Roadmap

Questa è la **fonte principale** sullo stato di Smart Camper Black Box. Se un altro documento dice il contrario, vale questa
pagina. La visione è in [VISION.md](VISION.md).

## Stato attuale

**Aggiornato il 22 dicembre 2026. Nessuna funzione è ancora stata provata su hardware reale.**

| Parola | Significato |
|---|---|
| **Scritta** | il codice esiste, compila e supera i test automatici |
| **In revisione** | è in una pull request aperta, non ancora in `main` |
| **Provata** | ha funzionato su un M5Stack e un camper veri |
| **Completata** | provata, corretta e unita a `main` |

| Milestone | Scritta | In revisione | Provata | Completata |
|---|---|---|---|---|
| **M1** Batteria sul display | sì | PR n. 1 | **no**, è il prossimo passo | no |
| **M1b** Robustezza e avvisi del BMS | sì | PR n. 4 | **no** | no |
| **M2** GPS e odometro | sì | PR n. 5 | **no**, modulo da identificare | no |
| **M3** Diario e rifornimenti | sì | PR n. 6 | **no**, microSD mai provata | no |
| **M4** Distributori | solo la logica, fuori dal firmware | PR n. 7 | **no** | no |
| **M1c** Frame reali e profili | no | | | |
| **M5** Formato `.scbb` e app compagna | no, solo progetto | | | |
| **M6** Logbook energia | no, solo progetto | | | |
| **M7** POI collaborativi | no, solo progetto | | | |
| **M8** LoRa mesh | no, solo studio | | | |

**Milestone completate: nessuna.** In `main` oggi ci sono presentazione, logo e licenza. Le PR sono impilate: ognuna parte
dalla precedente e vanno unite in ordine.

## Prossimi gate

Un gate è una prova da superare prima di andare avanti. Non hanno date: contano le prove.

| Gate | Superato quando | Sblocca |
|---|---|---|
| **G1** M1 sul M5Stack e sul BMS reale | la [checklist](docs/m1-hardware-test.md) è completa e i valori coincidono con l'app del BMS | unione di M1, prova di M1b |
| **G2** Frame reali nei test | i frame del BMS vero, senza identificativi, passano in CI | M1c, altri camper |
| **G3** Consumo e un giorno acceso | assorbimento misurato, nessun riavvio in 24 ore | M6 |
| **G4** GPS identificato e provato | una notte ferma senza chilometri inventati e un tragitto noto confrontato | unione di M2 |
| **G5** microSD provata | il diario si rilegge dopo più spegnimenti durante la scrittura | unione di M3, M6 |
| **G6** Privacy delle posizioni decisa | [decisione n. 4](docs/decisions.md) presa e applicata | uso di M3 consigliato ad altri |
| **G7** Persone per la moderazione | almeno due, con regole pubbliche | M7 |

## Nucleo, moduli, idee da non fare

**Regola:** il nucleo funziona da solo, offline e senza sensori aggiuntivi. Un modulo si può togliere senza rompere nulla.

### Nucleo

| Funzione | Stato | Documento |
|---|---|---|
| Lettura batteria e protezioni | M1, M1b | [bms-jbd-protocol.md](docs/bms-jbd-protocol.md) |
| Profili veicolo, batteria, BMS e hardware | da fare: **M1c** | [architecture.md](docs/architecture.md) |
| Diario di viaggio e rifornimenti | M3 | [m3-trip-diary.md](docs/m3-trip-diary.md) |
| Formato `.scbb` e app compagna locale | da fare: **M5** | [scbb-format.md](docs/scbb-format.md) |
| Logbook energia | da fare: **M6** | [energy-logbook.md](docs/energy-logbook.md) |

Il GPS arricchisce il nucleo ma non è obbligatorio: senza, restano batteria, energia e rifornimenti a mano.

### Moduli opzionali

| Modulo | Che cosa aggiunge | Difficoltà e rischio principale |
|---|---|---|
| GPS (M2) | distanza, soste, ora esatta | posizione: dato sensibile |
| POI offline e contributi (M4, **M7**) | luoghi utili, recensioni donate | licenze e moderazione |
| Manutenzione e scadenze | tagliandi, revisione, bombole | bassa: solo dati inseriti a mano |
| Spese di viaggio | costi oltre al carburante | bassa |
| Documenti offline | copie di libretto e assicurazione | alta sensibilità: solo nel vault cifrato |
| Temperature interne, frigo | sensori e storico | sensori da scegliere |
| Livellamento | inclinazione del camper | il Core Basic originale potrebbe non avere il sensore: serve un modulo |
| Acqua | livello dei serbatoi | sensori, installazione |
| Gas | livello, **mai** rilevazione fughe | non sostituisce un rilevatore certificato |
| Solare, DC-DC, inverter | sorgenti di energia vere, non dedotte | un protocollo per ogni marca |
| Meteo salvato | previsione scaricata prima di partire | richiede rete, a scelta; invecchia in fretta |
| OBD | dati motore dei mezzi che lo hanno | sola lettura; inutile sui camper degli anni '80 |
| TPMS | pressione gomme | protocolli radio diversi; non è un sistema di sicurezza |
| Sicurezza locale | avviso se il camper si muove | falsi allarmi; mai spacciarlo per antifurto |
| LoRa mesh (**M8**, da valutare) | messaggi senza copertura | [lora-mesh.md](docs/lora-mesh.md) |

### Idee da non fare

| Idea | Perché no |
|---|---|
| Cloud, account o abbonamento per usare le funzioni centrali | contrario al [manifesto](docs/manifesto.md) |
| Telemetria, anche "anonima" | un tracciato di viaggio identifica una persona anche senza nome |
| Scritture sul BMS | una sbagliata può danneggiare la batteria o togliere protezioni |
| Comandare gas, acqua, inverter o serrature | da informativo diventerebbe un sistema di sicurezza |
| Pubblicazione automatica di soste o foto | la donazione deve essere una scelta |
| Scraping o copia di database altrui | illecito o scorretto senza permesso |
| Navigatore passo passo | hardware inadatto, esistono ottime app offline |
| Classifiche, punti e profili pubblici | spingono a condividere più del necessario |
| SOS presentato come soccorso | nessuna garanzia di consegna: per le emergenze c'è il 112 |
| Blocco irreversibile del dispositivo ai soli firmware "ufficiali" | toglie il diritto di riparare e modificare |

## Dopo la prova hardware di M1: tre proposte

Prima di tutto: correggere ciò che la prova rivela e unire M1 e M1b. Poi, in quest'ordine:

### 1. M1c — Frame reali e profili

I frame della batteria vera entrano nei test, ripuliti da identificativi. I valori cablati diventano un profilo.

| Pro | Contro | Rischi |
|---|---|---|
| piccola, verificabile subito; ogni passo dopo poggia su dati veri; apre SCBB ad altri camper | poco visibile | scegliere dove tenere il profilo prima di aver provato la microSD |

### 2. M6 — Logbook energia, versione minima

Campioni al minuto, sessioni di carica e scarica, riepilogo di notte e giorno. Solo dati del BMS, sorgente "sconosciuta".

| Pro | Contro | Rischi |
|---|---|---|
| utile ogni giorno, anche da fermi e senza GPS; usa solo hardware già previsto | richiede SCBB sempre acceso; tiene occupato il BMS | assorbimento da misurare; microSD da provare; senza GPS l'ora manca |

### 3. M5 — `.scbb` 0.1 e visualizzatore offline

Specifica breve, file campione, controllo di validità e una pagina che apre il file sul computer senza Internet.

| Pro | Contro | Rischi |
|---|---|---|
| i dati escono dal dispositivo; si possono completare rifornimenti e note con una tastiera | è un secondo programma da mantenere | fissare il formato troppo presto: per questo 0.1, dichiarato instabile |

**Raccomandazione:** nell'ordine 1, 2, 3, ma le righe del logbook energia nascono già secondo la bozza `.scbb`, così non
serve convertirle. La prova di M2 e M3 sul camper può andare in parallelo quando il modulo GPS è identificato.

**Rimandare:** POI collaborativi, perché servono prima formato e app per la revisione; LoRa, perché richiede altro
hardware e regole da verificare; gli altri moduli, uno alla volta, quando qualcuno li usa davvero.

## Decisioni aperte

Spettano a Emanuele. Opzioni, rischi e raccomandazioni sono in [docs/decisions.md](docs/decisions.md).

| N. | Domanda | Oggi | Raccomandazione |
|---|---|---|---|
| 1 | Quale modulo GPS | GPS spento | quello già disponibile, da identificare |
| 2 | Quando finisce un viaggio | dopo 4 ore di sosta | tappe automatiche in viaggi aperti e chiusi a mano |
| 3 | Da dove prendere i POI | nessun database | OpenStreetMap |
| 4 | Posizioni su microSD: leggibili o cifrate | in chiaro | scelta alla prima configurazione, cifrate consigliate |
| 5 | Licenze di specifica, luoghi, recensioni, foto | nessuna pubblicazione | CC BY e CC0, ODbL, CC BY |
| 6 | Chi modera i contributi | nessuno, raccolta ferma | fatti a OpenStreetMap, recensioni a un piccolo gruppo |
| 7 | Quando riordinare le cartelle | nessuno spostamento | dopo l'unione di M1-M4 |
