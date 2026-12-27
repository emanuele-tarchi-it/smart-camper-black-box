# M4: "Hai fatto rifornimento?"

**Stato: progetto e prototipo della logica, con test nativi su dati inventati. Il firmware non la usa ancora e nel
repository non c'è alcun database di distributori.**

## Idea

Quando il camper si ferma accanto a un distributore, SCBB fa una domanda. Con "sì" salva un rifornimento da completare
(M3), con l'ora di inizio della sosta. Tutto avviene offline.

## Da dove prendere i distributori

| | A. OpenStreetMap | B. Anagrafica MIMIT | C. Nessun database |
|---|---|---|---|
| Copertura | Europa e mondo | solo Italia | ovunque |
| Licenza | [ODbL](https://www.openstreetmap.org/copyright/it): attribuzione e condivisione allo stesso modo del database derivato | [IODL 2.0](https://www.mimit.gov.it/it/open-data): attribuzione | nessuna |
| Pro | un solo formato per tutti i viaggi, corretto dalla comunità | dati ufficiali, aggiornati ogni giorno | niente da scaricare o aggiornare |
| Contro | copertura variabile, obblighi ODbL da rispettare con cura | coordinate dichiarate dai gestori, da verificare; all'estero non serve | nessuna domanda automatica: resta "Rifornimento adesso" di M3 |
| Rischio | distribuire il file senza rispettare la licenza | il file contiene anche dati dei gestori: vanno scartati, servono solo le coordinate | dimenticare i rifornimenti |

**Scelta di Emanuele, 27 dicembre 2026: A, OpenStreetMap.** Il file dei distributori resta **separato** dal firmware, con licenza e attribuzione
proprie, partendo da un estratto dei soli Paesi che servono. Prima di pubblicarlo la licenza va riletta con attenzione: questa è
una sintesi, non un parere legale.

Alternative e motivi: [decisions.md](decisions.md).

## Dimensioni stimate

Formato proposto: 4 byte per distributore più 8 per ogni cella di 0,1 gradi occupata, più 92 di intestazione.

| Area | Distributori | File stimato |
|---|---|---|
| Italia | circa 20.000 | 80 KB + celle, circa 110 KB |
| Più Paesi europei | ipotesi: 100.000 | 400 KB + celle, sotto 1 MB |

Il numero per l'Italia si ricava da un [comunicato MIMIT](https://www.mimit.gov.it/it/notizie-stampa/carburanti-mimit-quasi-il-60-distributori-ha-ridotto-prezzi-controlli-gdf-su-chi-non-ha-ancora-adeguato)
che indica 12.107 impianti come quasi il 60% del totale. Quello europeo è un'ipotesi di lavoro, non un dato.
Il numero di celle è una stima. Su microSD lo spazio non è un problema: conta leggere poco per ogni ricerca.

## Formato del file

Interi little-endian.

| Posizione | Byte | Contenuto |
|---|---|---|
| 0 | 4 | `SCBF` |
| 4 | 1+3 | versione (1), riservati |
| 8 | 4 | numero di celle |
| 12 | 4 | numero di distributori |
| 16 | 4 | data dei dati, UTC |
| 20 | 4 | CRC32 di tutto ciò che segue l'intestazione |
| 24 | 64 | attribuzione, obbligatoria: senza, il file viene rifiutato |
| 88 | 4 | CRC32 dell'intestazione |
| 92 | 8 × celle | id della cella, indice del primo distributore; in ordine di id |
| poi | 4 × distributori | scarto di latitudine e longitudine nella cella, 16 bit ciascuno |

Le celle sono di 0,1 gradi, id = riga × 3600 + colonna. La precisione è circa 17 cm. Nome, marca e prezzi non ci sono:
non servono alla domanda e invecchiano subito.

La ricerca (`lib/fuel/StationIndex`) legge le 9 celle intorno al punto con una ricerca binaria. Nel test con 20.000
distributori legge meno di 2,5 KB su circa 160.

## Quando chiedere

**Le soste le decide `MotionTracker`**, lo stesso stato di [odometro e diario](m2-gps-odometer.md#fermo-o-in-viaggio). Il prototipo non ha
soglie di velocità proprie: prima ne aveva, e un solo picco del GPS oltre 3 km/h azzerava l'attesa. In
[una notte alla finestra](m2-hardware-results.md#notte-intera-con-la-correzione) i picchi sono stati 139.

- La sosta comincia a `haltMs()` e il distributore si cerca da `haltPoint()`: picchi e deriva non spostano né l'ora né il punto.
- In `POSSIBILE PARTENZA` la domanda si nasconde; in `IN VIAGGIO` vale "dopo".
- Una domanda nuova si apre solo con il segnale GPS presente: senza, il camper potrebbe essere ripartito.
- Acceso da fermo non chiede nulla finché non ha viaggiato: non sa quando è cominciata la sosta.

| Regola | Valore proposto | Evita |
|---|---|---|
| Distanza dal distributore | 80 m | soste nelle vicinanze |
| Sosta minima | 3 minuti | semafori e code; ogni ripartenza confermata azzera il conto |
| Una domanda per sosta | finché non ci si allontana di 500 m | insistenza, notte accanto a un distributore |
| Silenzio dopo un "sì" | 20 km | doppioni |
| Rifornimento già inserito a mano | nessuna domanda | doppioni |
| In marcia | mai | distrazione |

| Risposta | Effetto |
|---|---|
| Sì | rifornimento da completare, con l'ora di inizio sosta |
| No | silenzio fino alla sosta successiva |
| Ricordamelo dopo | ripropone alla prossima sosta normale, al massimo due volte |
| Nessuna, e si riparte | come "dopo" |

Se ne rimandi due, viene ricordata la più recente. L'altra può restare nel diario solo come sosta: il M5Stack non rilegge il
diario, quindi trasformarla in rifornimento spetta alla futura app (M5).

## Limiti noti

- Le soglie non sono mai state provate su strada.
- Se il M5Stack si spegne con il motore, riaccendendolo al distributore non chiede: serve un'alimentazione continua.
- Sotto una tettoia senza segnale la domanda arriva solo quando il segnale torna.
- Nei piazzali molto grandi il punto sulla mappa può distare più di 80 m dalla pompa.
- Un bar accanto a un distributore è indistinguibile da un rifornimento: per questo si chiede e non si registra da soli.
- Le domande rimandate non sopravvivono ancora allo spegnimento.

## Aggiornamento dei dati

Proposta: un programma sul computer scarica i dati, tiene le sole coordinate e scrive un file nuovo da copiare sulla
microSD, a mano, una o due volte l'anno. Il M5Stack non scarica nulla. Il programma è ancora da scrivere.

## Passi per completarla

1. ~~Scelta della fonte~~: OpenStreetMap. Resta la verifica della licenza prima di distribuire il file.
2. Programma di conversione da OpenStreetMap, con controllo su un campione di distributori conosciuti.
3. Lettura da microSD e domanda sul display.
4. Prove su strada e taratura delle soglie.
