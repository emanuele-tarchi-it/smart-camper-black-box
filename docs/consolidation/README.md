# Consolidamento di VanLibre

> **Aggiornamento del 28 dicembre 2026: il congelamento è finito.** M1 è stata provata il 23 dicembre e le PR n. 1, 4, 5, 6, 7, 13 e 14
> sono in `main`. Questa cartella resta come **fotografia del 22 dicembre** e come registro delle decisioni prese allora. Per lo stato di
> oggi vale solo la [roadmap](../roadmap.md).

| Scritto il 22 dicembre | Oggi |
|---|---|
| Nessuna funzione provata su hardware | M1 e M1b provate con un BMS reale; M2 e M3 solo da fermo; M4 solo in parte |
| Privacy gate di M3: posizioni non salvate di norma | superato in altro modo: il diario è **sempre cifrato** e il M5Stack non può rileggerlo ([m3-privacy.md](../m3-privacy.md)) |
| Pila da unire in ordine, con *merge commit* | fatto fino alla n. 7. Resta la n. 8, da riportare su `main` |
| Release dopo M1b | **non fatta**: decide Emanuele |
| M5 più avanti | l'app web e l'app Android hanno una prima versione nei rispettivi rami, non unite |
| Ancora validi | [data-contract.md](data-contract.md) come confronto fra formati, [electrical-installation.md](electrical-installation.md) per l'alimentazione |

## Com'era il 22 dicembre 2026

Nuove funzioni congelate finché Emanuele non provava M1 sul M5Stack Core Basic collegato al BMS reale del Pilote.
Il motivo: nove pull request aperte prima di questa, 192 test automatici, zero funzioni provate su hardware vero.

**[E]** = deciso da Emanuele. **[P]** = proposta. Dove non è scritto, si tratta di fatti verificati nel codice.

| Documento | Risponde a |
|---|---|
| [status-matrix.md](status-matrix.md) | che cosa funziona davvero? |
| [merge-plan.md](merge-plan.md) | in che ordine si unisce, e che cosa si controlla? |
| [m3-privacy-gate.md](m3-privacy-gate.md) | come evitare posizioni in chiaro? |
| [data-contract.md](data-contract.md) | firmware, Android, Victron e `.scbb` parlano la stessa lingua? |
| [electrical-installation.md](electrical-installation.md) | come si alimenta nel camper? |

## Che cosa si può fare durante il congelamento

| Sì | No |
|---|---|
| prova M1 e correzioni che ne derivano | funzioni nuove, anche piccole |
| documenti, piani, correzione di errori | nuovi dispositivi, schermate, formati |
| preparare la prova: cavi, app del BMS, log | acquisti dettati da funzioni non provate |

## Ordine deciso [E]

M1 reale → unione ordinata e release onesta, con il privacy gate **prima di M3** → M1c, profili e frame reali → alimentazione e
installazione → V1 Victron reale e A1 Android reale → da 3 a 5 tester veri.

**Differenza dalla roadmap della PR n. 8:** lì, dopo M1c, vengono M6 (energia) e M5 (`.scbb`). Emanuele ha confermato che
vengono più avanti. La roadmap va aggiornata quando si unisce.

## I primi tre passi dopo M1

Seguono l'ordine deciso. La colonna finale è una proposta **[P]**.

| Passo | Pro | Contro | Rischi | Finito quando |
|---|---|---|---|---|
| **1. Unione ordinata e release onesta** | `main` contiene finalmente ciò che funziona; chi arriva può provarlo | molti controlli ripetitivi, nessuna novità | unire codice non provato e farlo sembrare pronto | il [piano](merge-plan.md) è completato e la release dice che cosa **non** è provato |
| **2. M1c: frame reali e profili** | i test usano dati veri; nome del BMS e valori del Ducato escono dal codice; altri camper possono provare | poco visibile | frame con identificativi pubblicati per errore; un profilo pensato su un solo camper | i frame ripuliti passano in CI e un altro BMS si configura senza ricompilare |
| **3. Alimentazione e consumo** | permette di lasciarlo acceso; senza, energia e diario non hanno senso | serve un tester e qualche giorno di misure | cablaggio sbagliato: incendio o danni; il consumo può risultare troppo alto | la [checklist](electrical-installation.md) è completa e ha retto 24 ore |

**Raccomandazione:** in quest'ordine, uno alla volta. Il passo 1 per primo, perché ogni correzione fatta dopo M1 va altrimenti
propagata in cinque branch. **Decide Emanuele.**

**Se M1 non funziona,** si corregge M1 e si ripete la prova. Nessuno di questi passi parte.

## Kit, nome e logo

La policy è nella **PR n. 11** (`TRADEMARK.md` e `docs/kit-and-quality.md`). Non è ripetuta qui, per non avere due versioni.
Confronto con ciò che ha chiesto Emanuele:

| Richiesta [E] | Nella PR n. 11 |
|---|---|
| Codice GPL, kit di terzi benvenuti anche a pochi euro | sì |
| Nessun lucchetto, seriale bloccante, firmware chiuso, funzione riservata | sì |
| "Compatibile con VanLibre" per chiunque, se vero, senza logo | sì |
| Nome e logo ufficiali con requisiti pubblici e verificabili | sì, dieci criteri proposti |
| VanLibre non è un marchio registrato | sì |
| Garanzia: comunità, montaggio errato e diritti di legge distinti | sì |
| Denominazione | solo "Official": **deciso [E]** |

**Rischio aperto:** altre attività del mondo camper usano già un nome uguale o molto simile. I registri ufficiali non sono stati
consultati. Va verificato **prima** di stampare o vendere qualunque cosa con quel nome.

## Decisioni prese da Emanuele il 22 dicembre 2026 [E]

| Tema | Decisione |
|---|---|
| Privacy gate di M3 | **prima** di unire M3; posizioni non salvate di norma ([opzione A](m3-privacy-gate.md)) |
| Unione | tutta la pila, con *merge commit*, mai *squash* ([opzione B](merge-plan.md)) |
| Release e stato pubblico | solo ciò che è **realmente provato** |
| Energia (M6) e `.scbb` (M5) | più avanti, dopo i passi dell'ordine deciso |
| Denominazione dei kit | solo **"Official"**, mai "Certified" |
| Nome VanLibre | verificarlo prima di spenderci soldi |
| Adesso | nessuna funzione nuova e nessuna unione finché M1 non è provata su hardware reale |

## Ancora aperte, senza fretta

| Tema | Raccomandazione [P] | Blocca |
|---|---|---|
| Dove tenere la chiave Victron | solo sul telefono | V2, non V1 |
| Chi sono i tester e che cosa ricevono | persone con BMS diversi, istruzioni scritte | ultimo passo |
