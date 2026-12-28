# Struttura del repository

## In breve

Le cartelle **nuove** sono già al loro posto. I file **esistenti non sono stati spostati**: M1-M4 sono unite, ma altri rami aperti
(app web, Android, Victron) toccano le stesse cartelle. Lo spostamento si fa dopo, in una volta sola.

## Oggi

```text
smart-camper-black-box/
├── README.md  VISION.md  ROADMAP.md  LICENSE
├── platformio.ini
├── assets/               logo
├── docs/
│   ├── hardware/         indice e scheda del Core Basic
│   ├── milestones/       indice
│   └── *.md              visione, architettura, milestone
├── examples/             solo dati sintetici, controllati in CI
├── include/  src/        firmware per M5Stack Core
├── lib/                  logica senza hardware
├── test/                 test nativi
├── tools/                anteprima interfaccia, controlli
└── .github/workflows/
```

## Dove vogliamo arrivare

| Oggi | Domani | Rischio | Perché |
|---|---|---|---|
| `docs/m1-technical-notes.md` | `docs/milestones/m1-bms-display.md` | basso | link |
| `docs/m1-hardware-test.md` | `docs/milestones/m1-hardware-test.md` | medio | è la guida in uso per la prova |
| `docs/m1b-…`, `m2-…`, `m3-…`, `m4-…` | `docs/milestones/` | medio | citati nel codice e sul display |
| `docs/bms-jbd-protocol.md` | `docs/hardware/bms-jbd.md` | medio | citato in 5 file di codice e test |
| sezione GPS di M2 | `docs/hardware/gps-modules.md` | basso | va divisa a mano |
| `src/`, `include/` | `firmware/m5stack-core/` | **alto** | tutte le PR li modificano |
| `test/` | `test/` | nessuno | vedi sotto |
| `lib/jbd` | `lib/bms-jbd` | **alto** | come `src/` |
| `lib/gnss` | `lib/gps-nmea` | **alto** | contiene anche distanza e odometro |
| `lib/diary` | `lib/trip-diary` | **alto** | come `src/` |
| `lib/fuel` | `lib/poi` | medio | ha senso con M7, quando non saranno solo distributori |
| `lib/bordo_core`, `lib/common` | `lib/scbb-core` | **alto** | da dividere: contiene anche parti del BMS e dell'interfaccia |

**Una differenza dalla proposta iniziale:** `test/` resterebbe alla radice. I test provano la logica in `lib/`, non un
firmware per una scheda precisa. Metterli sotto `firmware/m5stack-core/` suggerirebbe che servano l'hardware.

**Cartelle non ancora create**, perché sarebbero vuote: `lib/energy-logbook`, `tools/poi-converter`,
`tools/scbb-format-validator`, `tools/log-tools`. Nascono con il primo file vero.

## Spostare adesso o dopo

| | Pro | Contro |
|---|---|---|
| **Adesso** | struttura pulita da subito | conflitti a catena nelle PR n. 1, 4, 5, 6 e 7; la guida di M1 cambierebbe a prova in corso; se la prova richiede correzioni, si fanno due volte |
| **Dopo l'unione di M1-M4** | nessuna PR da rifare; `git` segue la storia dei file | per un po' convivono due stili |

**Deciso: dopo**, con `test/` alla radice. È la [decisione V4](vision-decisions.md).

## Piano di migrazione

**Quando:** nessuna PR aperta sul codice. Le PR n. 1, 4, 5, 6 e 7 sono già unite.

1. **PR A, soli documenti.** `git mv` verso `docs/milestones/` e `docs/hardware/`; percorsi aggiornati nei commenti e sul
   display. Nei vecchi percorsi resta una riga di rimando.
2. **PR B, soli spostamenti di codice.** `git mv` senza cambiare il contenuto, così la storia resta leggibile. In
   `platformio.ini`:

   ```ini
   [platformio]
   src_dir = firmware/m5stack-core/src
   include_dir = firmware/m5stack-core/include
   ```

   `lib_dir` e `test_dir` restano quelli predefiniti.
3. **PR C, divisione di `bordo_core`.** Qui il contenuto cambia, quindi resta separata.
4. Dopo ogni PR: CI verde su Linux e macOS, stesso numero di test, flash e RAM uguali. Una differenza va spiegata.
5. Una prova sul M5Stack dopo la PR B.

**Tornare indietro:** ogni PR si annulla da sola con un `revert`.

La configurazione al punto 2 non è stata provata: la verificherà la CI della PR B.
