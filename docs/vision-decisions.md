# Decisioni sulla visione

Le decisioni operative sulle milestone (GPS, viaggi, distributori) sono in [decisions.md](decisions.md). Qui ci sono quelle nate dalla
visione. Hanno la lettera V per non confondere i numeri.

## V1. Posizioni sulla microSD: decisa e realizzata

Il 22 dicembre 2026 Emanuele ha scelto posizioni e diario **cifrati di norma**. Il 25 dicembre ha precisato: dopo l'attivazione il diario è
**sempre** cifrato, il M5Stack scrive soltanto e non chiede PIN. È in `main` con M3: [m3-privacy.md](m3-privacy.md).

La possibilità di tenere il diario leggibile, prevista il 22 dicembre, **non esiste**: chi vuole i dati in chiaro li esporta dall'app.

## V2. Licenze di specifica, luoghi, recensioni e foto

**Provvisorio:** nessuna, non si pubblica nulla.

| Opzione | Pro | Contro e rischi |
|---|---|---|
| A. Specifica CC BY 4.0 con schemi CC0; luoghi ODbL; recensioni e foto CC BY 4.0 | scambio possibile con OpenStreetMap e Mangrove; chiunque può adottare il formato | tre licenze da spiegare; anche chi vende può usare i dati |
| B. Tutto con obbligo di condivisione allo stesso modo | nessuno può chiudere i dati | recensioni non scambiabili con Mangrove; meno produttori adottano il formato |
| C. Vietato l'uso commerciale | sembra proteggere | non è licenza aperta, incompatibile con OpenStreetMap; esclude anche piccoli gestori |

**Raccomandazione: A.** Una licenza aperta non si revoca per le copie già distribuite: va scelta prima di raccogliere.
Dettagli in [community-poi.md](community-poi.md).

## V3. Chi modera i contributi

**Provvisorio:** nessuno, quindi la raccolta non parte.

| Opzione | Pro | Contro e rischi |
|---|---|---|
| A. Emanuele, con pochi volontari, su GitHub | si può iniziare in piccolo | tempo ogni settimana; serve un account per inviare |
| B. Solo contributi di fatti verso OpenStreetMap | regole e comunità già esistenti | niente recensioni; serve un account OSM |
| C. Associazione o gruppo già attivo | più persone, più continuità | da trovare; accordi da fare |

**Raccomandazione: B per i fatti, A per le recensioni**, e solo quando ci sono almeno due persone disponibili.

## V4. Quando riordinare le cartelle del repository: decisa

**Dopo l'unione di M1-M4, in PR di soli spostamenti** (22 dicembre 2026). M1-M4 sono unite dal 27 dicembre 2026; restano aperte PR che
toccano il codice (Android, Victron, app web), quindi lo spostamento aspetta ancora. `test/` resta alla radice.
Piano in [repository-structure.md](repository-structure.md).

## Altre decisioni prese

| Tema | Decisione |
|---|---|
| **Account** | SCBB funziona senza. GitHub e OpenStreetMap servono solo a chi vuole contribuire, mai per usare il dispositivo o leggere i propri dati |
| **Condivisione** | chi dona può smettere e chiedere la rimozione dalle edizioni future. Le copie già scaricate non si possono richiamare, e va scritto prima di donare |
| **LoRa** | messaggi brevi, convoglio, avvisi locali. Niente database di POI, niente SOS presentato come sostituto del 112. L'impersonificazione è un rischio dichiarato |
| **Ordine dopo M1** | il 22 dicembre: M1c, M6, M5. **Superato dai fatti:** dopo M4 il lavoro è passato all'app del diario (M5) e ad Android. Il nuovo ordine è da confermare |
