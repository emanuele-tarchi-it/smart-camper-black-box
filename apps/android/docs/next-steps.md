# Prossimi passi di SCBB Mobile

Proposta. La fonte ufficiale resta `ROADMAP.md`, che oggi vive nella PR n. 8: questa pagina non la modifica.

| Milestone | Pro | Contro | Rischi |
|---|---|---|---|
| **A1. Prova reale e firma stabile**: telefono, BMS, una notte a schermo spento, un tragitto noto; chiave di firma di Emanuele | scopre subito se Bluetooth e registrazione reggono; gli aggiornamenti non cancellano i dati | niente funzioni nuove; dipende dal telefono | il BMS può rispondere diversamente; chiave persa o esposta |
| **A2. Tracce e grafici**: percorso GPX nel vault, energia per giorno, `days.csv` | il diario diventa utile da rileggere | più dati sensibili e più spazio | consumo del telefono; serve un formato dei dati già stabile |
| **A3. Compagna del M5Stack**: aprire i dati della microSD, completare i rifornimenti, chiavi per il vault | realizza l'idea di un solo diario per i due apparecchi | richiede M3 riprogettata con posizioni cifrate | due diari che divergono: servono regole di unione prima del codice |

**Raccomandazione: A1, e nient'altro finché non è fatta.** Viene dopo la prova hardware M1, che insegna anche come risponde
davvero il BMS. A2 e A3 poggiano su Bluetooth e GPS mai visti funzionare.

## Testo proposto per `ROADMAP.md`

Da aggiungere quando la PR n. 8 sarà in `main`:

| Milestone | Scritta | In revisione | Provata | Completata |
|---|---|---|---|---|
| **A0** SCBB Mobile, prima bozza Android | sì | PR n. 9 | **no**, solo emulatore con dati inventati | no |
