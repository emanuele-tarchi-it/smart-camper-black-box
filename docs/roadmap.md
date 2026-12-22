# Roadmap

"Provata" vuol dire su M5Stack e camper reali. **Finora nessuna milestone lo è.** La priorità è la prova hardware di M1 e
l'uso dei frame reali del BMS nei test.

## Stato delle milestone scritte

| Milestone | Codice | Test nativi | Compila | Provata su hardware |
|---|---|---|---|---|
| **M1** Batteria sul display | scritto, PR n. 1 | sì | sì | **no**, prova prevista |
| **M1b** Robustezza BMS | scritto, PR n. 4 | sì | sì | **no** |
| **M2** GPS e odometro | scritto, PR n. 5 | sì | sì | **no**, modulo da identificare |
| **M3** Diario e rifornimenti | scritto, PR n. 6 | sì | sì | **no**, microSD mai provata |
| **M4** Distributori | solo prototipo della logica, PR n. 7 | sì | non applicabile | no |

Le PR sono impilate: ognuna parte dalla precedente e vanno unite in ordine.

## Nucleo, moduli, idee da non fare

**Regola:** il nucleo funziona da solo, offline e senza sensori aggiuntivi. Un modulo si può togliere senza rompere nulla.

### Nucleo

| Funzione | Stato | Documento |
|---|---|---|
| Lettura batteria e protezioni | M1, M1b | [bms-jbd-protocol.md](bms-jbd-protocol.md) |
| Profili veicolo, batteria, BMS e hardware | da fare: **M1c** | [architecture.md](architecture.md) |
| Diario di viaggio e rifornimenti | M3 | [m3-trip-diary.md](m3-trip-diary.md) |
| Formato `.scbb` e app compagna locale | da fare: **M5** | [scbb-format.md](scbb-format.md) |
| Logbook energia | da fare: **M6** | [energy-logbook.md](energy-logbook.md) |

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
| LoRa mesh (**M8**, da valutare) | messaggi senza copertura | [lora-mesh.md](lora-mesh.md) |

### Idee da non fare

| Idea | Perché no |
|---|---|
| Cloud, account o abbonamento per usare le funzioni centrali | contrario al manifesto |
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

Le scelte aperte sono in [decisions.md](decisions.md).
