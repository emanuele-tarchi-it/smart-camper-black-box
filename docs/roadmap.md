# Roadmap

"Provata" vuol dire su M5Stack e camper reali. Finora lo sono M1 e M1b, su una scheda e un BMS;
M2 solo da fermo. Esiti e limiti: [M1](m1-hardware-results.md), [M1b](m1b-hardware-results.md), [M2](m2-hardware-results.md).

| Milestone | Codice | Test nativi | Compila | Provata su hardware |
|---|---|---|---|---|
| **M1** Batteria sul display | in `main`, PR n. 1 unita | sì | sì | **sì**, 23/12/2026, con i limiti indicati |
| **M1b** Robustezza BMS | in `main`, PR n. 4 unita | sì | sì | **sì**, 25/12/2026, avvisi di protezione non osservati |
| **M2** GPS e odometro | in `main`, PR n. 5, correzione della deriva n. 13 e ora italiana n. 14 unite | sì | sì | **solo da fermo**, 25-27/12/2026, un Module GPS NEO-M8N, notte intera compresa; guida, gallerie e ora legale no |
| **M3** Diario cifrato in sola scrittura e rifornimenti | scritto, in revisione nella PR n. 6 | sì | sì | **no**: attivazione fallita il 27/12/2026, corretta, da riprovare |
| **M4** Distributori | da progettare | | | no |
| **M5** App per leggere, completare ed esportare | non iniziata | | | no |

Le PR sono impilate: ognuna parte dalla precedente. M1, M1b e M2 sono unite; le altre vanno unite in ordine, dalla M3 in poi.

**M3 e M5 sono legate:** il M5Stack non può rileggere il diario. L'app per leggerlo non esiste, né per Android né per iPhone. Finché manca, si registra e si verifica il formato con diari di
prova. Procedura di lettura, custodia del codice e decisioni rinviabili: [m3-privacy.md](m3-privacy.md#lettura-nellapp-m5-da-realizzare).
