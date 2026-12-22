# Decisioni di Emanuele

**Prese il 22 dicembre 2026:** n. 4, n. 7, account, condivisione, LoRa e ordine delle milestone. **Ancora aperte:** n. 1, 2, 3, 5, 6.


Finché non vengono prese, il progetto usa la scelta provvisoria indicata: tutte si possono cambiare.

## 1. Quale modulo GPS

**Provvisorio:** GPS spento, pin non configurato.

| Opzione | Pro | Contro e rischi |
|---|---|---|
| A. Usare il modulo che hai già | nessuna spesa | va identificato: sigla, DIP e pin; alcuni pin disturbano l'avvio |
| B. Module GPS M003 (NEO-M8N) | pin fissi, GPIO 16, configurazione già pronta | da acquistare; antenna da portare in vista del cielo |
| C. Module GNSS M135 (NEO-M9N) | più recente e preciso, ha anche altri sensori | da acquistare; DIP da impostare; sensori non usati da SCBB |

**Raccomandazione: A.** Mandami la sigla o una foto del retro. Se non hai ancora comprato nulla, B è la più semplice.
Dettagli in [m2-gps-odometer.md](m2-gps-odometer.md).

## 2. Quando finisce un viaggio

**Provvisorio:** dopo 4 ore di sosta.

| Opzione | Pro | Contro e rischi |
|---|---|---|
| A. Dopo una sosta di 4 ore | automatico; ogni tappa ha i suoi chilometri | una vacanza di 10 giorni diventa molti viaggi |
| B. Solo a mano, dal menu | una vacanza è un viaggio solo, con le sue tappe | se lo dimentichi, viaggi diversi si fondono |
| C. Tappe automatiche dentro viaggi aperti e chiusi a mano | la più fedele a un diario | più voci nel menu e più codice; va aggiunta a M3 |

**Nota, dopo il manifesto:** un viaggio con tappe è anche ciò che serve alla revisione viaggio e al formato `.scbb`.

**Raccomandazione: C**, ma dopo qualche settimana di uso reale con A. Le soste restano nel file con ora e durata: i dati
raccolti prima si potranno riorganizzare.

## 3. Da dove prendere i distributori

**Provvisorio:** nessun database, nessuna domanda automatica.

| Opzione | Pro | Contro e rischi |
|---|---|---|
| A. OpenStreetMap | tutta Europa, un solo formato | licenza ODbL da rispettare se distribuisci il file |
| B. Anagrafica MIMIT | dati ufficiali, licenza IODL 2.0 | solo Italia, coordinate da verificare |
| C. Nessuno | niente da mantenere | i rifornimenti si segnano solo a mano |

**Raccomandazione: A** se viaggi anche all'estero, **B** se resti in Italia.
**Nota, dopo il manifesto:** con "per tutti i camperisti" e più tipi di POI, l'opzione A è quella coerente.

Dettagli in [m4-fuel-stations.md](m4-fuel-stations.md).

## 4. Posizioni sulla microSD: leggibili o cifrate — DECISA

**Decisione:** posizioni e diario sensibile **cifrati di norma**. Alla prima configurazione si può scegliere esplicitamente di
tenerli leggibili. I dati non sensibili restano apribili con strumenti gratuiti.

**M3 non va usata in viaggio** finché questa parte non è progettata bene: oggi scrive in chiaro.

| Opzione valutata | Esito |
|---|---|
| Tutto in chiaro | scartata: chi prende la scheda vede dove dormi e quando sei via |
| Sempre cifrato, senza scelta | scartata: toglie la libertà di leggere i propri file come si vuole |
| **Cifrato di norma, scelta esplicita** | **scelta** |

Da progettare: chiavi e recupero, che cosa succede ai diari già scritti in chiaro, prestazioni sull'ESP32, e se il logbook
energia vada considerato sensibile: non dice dove sei, ma dice quando il camper è abitato.
Punto di partenza in [scbb-format.md](scbb-format.md).

## 5. Licenze di specifica, luoghi, recensioni e foto

**Provvisorio:** nessuna, non si pubblica nulla.

| Opzione | Pro | Contro e rischi |
|---|---|---|
| A. Specifica CC BY 4.0 con schemi CC0; luoghi ODbL; recensioni e foto CC BY 4.0 | scambio possibile con OpenStreetMap e Mangrove; chiunque può adottare il formato | tre licenze da spiegare; anche chi vende può usare i dati |
| B. Tutto con obbligo di condivisione allo stesso modo | nessuno può chiudere i dati | recensioni non scambiabili con Mangrove; meno produttori adottano il formato |
| C. Vietato l'uso commerciale | sembra proteggere | non è licenza aperta, incompatibile con OpenStreetMap; esclude anche piccoli gestori |

**Raccomandazione: A.** Una licenza aperta non si revoca per le copie già distribuite: va scelta prima di raccogliere.
Dettagli in [community-poi.md](community-poi.md).

## 6. Chi modera i contributi

**Provvisorio:** nessuno, quindi la raccolta non parte.

| Opzione | Pro | Contro e rischi |
|---|---|---|
| A. Emanuele, con pochi volontari, su GitHub | si può iniziare in piccolo | tempo ogni settimana; serve un account per inviare |
| B. Solo contributi di fatti verso OpenStreetMap | regole e comunità già esistenti | niente recensioni; serve un account OSM |
| C. Associazione o gruppo già attivo | più persone, più continuità | da trovare; accordi da fare |

**Raccomandazione: B per i fatti, A per le recensioni**, e solo quando ci sono almeno due persone disponibili.

## 7. Quando riordinare le cartelle del repository — DECISA

**Provvisorio:** solo aggiunte, nessun file esistente spostato.

| Opzione | Pro | Contro e rischi |
|---|---|---|
| A. Subito | ordine immediato | conflitti in cinque PR aperte e cambia i comandi durante la prova di M1 |
| B. Dopo l'unione di M1-M4, in una PR di soli spostamenti | nessuna PR da correggere, storia dei file conservata | per qualche tempo la struttura è mista |
| C. Mai | nessun lavoro | con una seconda scheda o l'app diventerebbe confusa |

**Decisione: B.** Prima la prova di M1 e l'unione delle PR, poi una migrazione pulita. `test/` resta alla radice, perché i test
nativi non dipendono dalla scheda. Piano in [repository-structure.md](repository-structure.md).

## Altre decisioni prese

| Tema | Decisione |
|---|---|
| **Account** | SCBB funziona senza. GitHub e OpenStreetMap servono solo a chi vuole contribuire, mai per usare il dispositivo o leggere i propri dati |
| **Condivisione** | chi dona può smettere e chiedere la rimozione dalle edizioni future. Le copie già scaricate non si possono richiamare, e va scritto prima di donare |
| **LoRa** | messaggi brevi, convoglio, avvisi locali. Niente database di POI, niente SOS presentato come sostituto del 112. L'impersonificazione è un rischio dichiarato |
| **Ordine dopo M1** | M1c, poi M6, poi M5. POI collaborativi e LoRa dopo |
