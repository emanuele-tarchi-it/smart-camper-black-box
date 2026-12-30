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
| **M4** Distributori | firmware e convertitore da OpenStreetMap nella PR n. 7, non unita | sì | sì | **solo in parte**, 27/12/2026: elenco letto dalla microSD e numero sul display; domanda dopo una sosta su strada no. Convertitore provato davvero su PC |
| **M5** App web per leggere, completare ed esportare, anche da iPhone | nel branch `feature/m5-scbb-energy`, non unita | sì | | no |
| **Android** App: diario del M5Stack, oppure diario proprio senza hardware | nel branch `feature/android-standalone`, non unita | sì | vedi CI | **no**, nessun telefono vero |

Le scelte ancora aperte sono in [decisions.md](decisions.md).

Le PR sono impilate: ognuna parte dalla precedente. M1, M1b, M2 e M3 sono unite; le altre vanno unite in ordine, dalla M4 in poi.

**Come si dividono i compiti.** Il M5Stack è il cuore, facoltativo: registra da solo. L'[app Android](../apps/android-companion/README.md) funziona anche
senza. L'app web serve a chi ha un iPhone, o un computer. Nessuna delle tre chiede account, cloud o abbonamento.

Prossimi passi Android, da decidere: prova su un telefono vero, firma stabile, poi batteria in sola lettura (BMS, Victron) e registrazione automatica.

**M3 e M5 sono legate:** il M5Stack non può rileggere il diario. Le app per leggerlo esistono solo nei branch, provate con diari inventati. Finché non sono provate davvero, si registra e si verifica il formato con diari di
prova. Procedura di lettura, custodia del codice e decisioni rinviabili: [m3-privacy.md](m3-privacy.md#lettura-nellapp-m5-da-realizzare).
