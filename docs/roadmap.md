# Roadmap

"Provata" vuol dire su M5Stack e camper reali. Finora lo sono M1 e M1b, su una scheda e un BMS;
M2 solo da fermo. Esiti e limiti: [M1](m1-hardware-results.md), [M1b](m1b-hardware-results.md), [M2](m2-hardware-results.md).

| Milestone | Codice | Test nativi | Compila | Provata su hardware |
|---|---|---|---|---|
| **M1** Batteria sul display | in `main`, PR n. 1 unita | sì | sì | **sì**, 23/12/2026, con i limiti indicati |
| **M1b** Robustezza BMS | in `main`, PR n. 4 unita | sì | sì | **sì**, 25/12/2026, avvisi di protezione non osservati |
| **M2** GPS e odometro | in `main`, PR n. 5 unita | sì | sì | **solo da fermo**, 25/12/2026, un Module GPS NEO-M8N; non in marcia |
| **M3** Diario cifrato e rifornimenti | scritto, in revisione nella PR n. 6 | sì | sì | **no**, cifratura e microSD mai provate |
| **M4** Distributori | da progettare | | | no |
| **M5** Esportazione | non iniziata | | | no |

Le PR sono impilate: ognuna parte dalla precedente. M1, M1b e M2 sono unite; le altre vanno unite in ordine, dalla M3 in poi.
