# Roadmap

"Provata" vuol dire su M5Stack e camper reali. Finora lo sono M1 e M1b, su una scheda e un BMS;
M2 e M3 solo da fermo, M4 solo in parte. Esiti e limiti: [M1](m1-hardware-results.md), [M1b](m1b-hardware-results.md), [M2](m2-hardware-results.md),
[M3](m3-hardware-results.md), [M4](m4-fuel-stations.md#prova-sul-m5stack).

| Milestone | Codice | Test nativi | Compila | Provata su hardware |
|---|---|---|---|---|
| **M1** Batteria sul display | in `main`, PR n. 1 unita | sì | sì | **sì**, 23/12/2026, con i limiti indicati |
| **M1b** Robustezza BMS | in `main`, PR n. 4 unita | sì | sì | **sì**, 25/12/2026, avvisi di protezione non osservati |
| **M2** GPS e odometro | in `main`, PR n. 5, correzione della deriva n. 13 e ora italiana n. 14 unite | sì | sì | **solo da fermo**, 25-27/12/2026, un Module GPS NEO-M8N, notte intera compresa; guida, gallerie e ora legale no |
| **M3** Diario cifrato in sola scrittura e rifornimenti | in `main`, PR n. 6 unita | sì | sì | **solo da fermo**, 27/12/2026: attivazione, riavvio, scrittura cifrata e ripartenza dopo una microSD formattata, con diari di prova; riaperto sul PC con il codice; viaggi reali no |
| **M4** Distributori | in `main`, PR n. 7 unita: firmware e convertitore da OpenStreetMap | sì | sì | **solo in parte**, 27/12/2026: elenco letto dalla microSD e numero sul display; domanda dopo una sosta su strada no. Convertitore provato davvero su PC |
| **M5** App per leggere, completare ed esportare | prima versione nel ramo `feature/m5-reader-web`, non unita | in browser veri, con diari inventati | non serve | **no**: né con un diario del M5Stack, né su telefoni reali |

Le scelte ancora aperte sono in [decisions.md](decisions.md).

M1, M1b, M2, M3 e M4 sono unite. M5 parte da `main`.

**M3 e M5 sono legate:** il M5Stack non può rileggere il diario. L'app è una pagina web per iPhone, Android e PC: [m5-app.md](m5-app.md).
Finché non viene provata con un diario del M5Stack e su telefoni reali, solo diari di prova. Procedura di lettura: [m3-privacy.md](m3-privacy.md#lettura-nellapp-m5).
