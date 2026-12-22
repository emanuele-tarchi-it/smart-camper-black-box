# Decisioni che spettano a Emanuele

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

## 4. Posizioni sulla microSD: leggibili o cifrate

**Provvisorio:** in chiaro, come scritto in M3.

| Opzione | Pro | Contro e rischi |
|---|---|---|
| A. Tutto in chiaro | si legge sempre, nessuna chiave da perdere | chi prende la scheda vede dove dormi e quando sei via |
| B. Posizioni sempre nel vault | protezione vera | chiave persa, posizioni perse; per rileggerle serve l'app |
| C. Scelta alla prima configurazione, B consigliata | rispetta entrambe le promesse | due percorsi da mantenere e provare |

**Raccomandazione: C.** Fino ad allora, usa M3 sapendo che la scheda è leggibile da chiunque.
Dettagli in [scbb-format.md](scbb-format.md).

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

## 7. Quando riordinare le cartelle del repository

**Provvisorio:** solo aggiunte, nessun file esistente spostato.

| Opzione | Pro | Contro e rischi |
|---|---|---|
| A. Subito | ordine immediato | conflitti in cinque PR aperte e cambia i comandi durante la prova di M1 |
| B. Dopo l'unione di M1-M4, in una PR di soli spostamenti | nessuna PR da correggere, storia dei file conservata | per qualche tempo la struttura è mista |
| C. Mai | nessun lavoro | con una seconda scheda o l'app diventerebbe confusa |

**Raccomandazione: B.** Piano completo in [repository-structure.md](repository-structure.md).
