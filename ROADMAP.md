# Roadmap

Qui c'è la **direzione**: gate, moduli, idee da non fare. Lo **stato** di ogni milestone è in un posto solo,
[docs/roadmap.md](docs/roadmap.md): se le due pagine non concordano, vale quella. La visione è in [VISION.md](VISION.md).

## In breve

**Aggiornato il 28 dicembre 2026.** M1, M1b, M2, M3 e M4 sono in `main`. M1 e M1b sono provate su un M5Stack e un BMS reali; M2 e M3
solo da fermo; M4 solo in parte. **Nessun viaggio reale è stato ancora registrato.**

| Milestone futura | Stato |
|---|---|
| **M5** App per leggere, completare ed esportare il diario | prima versione web e prima versione Android, ciascuna nel proprio ramo, non unite |
| **M1c** Frame reali e profili | da fare |
| **M6** Logbook energia | solo progetto |
| **M7** POI collaborativi | solo progetto |
| **M8** LoRa mesh | solo studio |
| Formato di scambio `.scbb` | solo bozza |

## Prossimi gate

Un gate è una prova da superare prima di andare avanti. Non hanno date: contano le prove.

| Gate | Superato quando | Stato |
|---|---|---|
| **G1** M1 sul M5Stack e sul BMS reale | i valori coincidono con l'app del BMS | **superato**, 23/12/2026, [con i suoi limiti](docs/m1-hardware-results.md) |
| **G2** Frame reali nei test | i frame del BMS vero, senza identificativi, passano in CI | aperto; sblocca M1c |
| **G3** Consumo e un giorno acceso | assorbimento misurato, nessun riavvio in 24 ore | aperto; sblocca M6 |
| **G4** GPS identificato e provato | una notte ferma senza chilometri inventati e un tragitto noto confrontato | **metà**: [notte superata](docs/m2-hardware-results.md), tragitto no |
| **G5** microSD provata | il diario si rilegge dopo più spegnimenti durante la scrittura | **in parte**: [riavvio e rilettura sul PC](docs/m3-hardware-results.md); spegnimenti durante la scrittura solo simulati |
| **G6** Posizioni cifrate | scritte, lette e provate | **in parte**: cifratura in `main` e provata da fermo. Prima dei viaggi veri manca un'app provata con un diario del M5Stack |
| **G7** Persone per la moderazione | almeno due, con regole pubbliche | aperto; sblocca M7 |

## Nucleo, moduli, idee da non fare

**Regola:** il nucleo funziona da solo, offline e senza sensori aggiuntivi. Un modulo si può togliere senza rompere nulla.

### Nucleo

| Funzione | Stato | Documento |
|---|---|---|
| Lettura batteria e protezioni | M1, M1b | [bms-jbd-protocol.md](docs/bms-jbd-protocol.md) |
| Profili veicolo, batteria, BMS e hardware | da fare: **M1c** | [architecture.md](docs/architecture.md) |
| Diario di viaggio e rifornimenti | M3 | [m3-trip-diary.md](docs/m3-trip-diary.md) |
| App compagna locale e formato `.scbb` | app in revisione: **M5**; formato solo in bozza | [scbb-format.md](docs/scbb-format.md) |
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

## Sequenza approvata il 22 dicembre 2026

Emanuele aveva approvato quest'ordine prima della prova di M1. Da allora il lavoro è passato all'app del diario: senza, M3 non è
utilizzabile. L'ordine dei passi 1 e 2 è **da confermare**.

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

### 3. Formato `.scbb` 0.1

Il visualizzatore offline del diario esiste già come prima versione di M5; qui resta il formato di scambio.

Specifica breve, file campione, controllo di validità e una pagina che apre il file sul computer senza Internet.

| Pro | Contro | Rischi |
|---|---|---|
| i dati escono dal dispositivo; si possono completare rifornimenti e note con una tastiera | è un secondo programma da mantenere | fissare il formato troppo presto: per questo 0.1, dichiarato instabile |

**Dopo:** POI collaborativi, perché servono prima formato e app per la revisione; LoRa, perché richiede altro
hardware e regole da verificare; gli altri moduli, uno alla volta, quando qualcuno li usa davvero.

## Decisioni aperte

Spettano a Emanuele. Opzioni, rischi e raccomandazioni sono nelle pagine collegate.

| Domanda | Oggi | Raccomandazione |
|---|---|---|
| [Quando finisce un viaggio](docs/decisions.md) | dopo 4 ore di sosta | tappe automatiche in viaggi aperti e chiusi a mano |
| [V2. Licenze di specifica, luoghi, recensioni, foto](docs/vision-decisions.md) | nessuna pubblicazione | CC BY e CC0, ODbL, CC BY |
| [V3. Chi modera i contributi](docs/vision-decisions.md) | nessuno, raccolta ferma | fatti a OpenStreetMap, recensioni a un piccolo gruppo |
