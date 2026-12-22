# POI collaborativi

**Stato: progetto. Nessun codice, nessun dato, nessun servizio attivo.** M4 contiene solo un prototipo per i distributori.

Come i vecchi file di punti di interesse dei TomTom: gratuiti, offline, fatti da chi viaggia. Con una differenza: nulla parte
senza che tu lo voglia.

## Due mondi separati

| | Privato | Pubblico |
|---|---|---|
| Che cosa | le tue soste, voti, note, foto | luoghi e recensioni donati |
| Dove | dispositivo e app, meglio nel vault | file aperti, scaricabili da tutti |
| Contiene quando e chi | sì | **mai** l'ora della sosta né il viaggio |

Sono file diversi, con identificativi diversi. Un luogo donato non rimanda mai alla sosta da cui è nato.

## Dal viaggio al contributo

1. **In viaggio** SCBB registra una sosta. È solo una *candidata*, sul dispositivo.
2. **A casa**, nella revisione viaggio, scegli tu: ignora, tieni per te, dona.
3. **Se doni** scrivi nome, tipo, servizi, voto, recensione, foto. Ogni campo ha il suo interruttore, spento all'inizio.
4. **Anteprima esatta:** vedi il file così com'è, non un riassunto. Ciò che non c'è lì non parte.
5. **Esporti** un file di contributo. L'invio lo fai tu, dove vuoi.
6. **Una persona lo rivede** prima della pubblicazione.

### Prima dell'anteprima

- Posizione: il punto del **luogo**, scelto sulla mappa, non quello dove hai parcheggiato.
- Data: solo mese e anno.
- Blocco vicino a casa: nessun contributo entro una distanza dai luoghi che hai segnato come privati.
- Foto: metadati eliminati, compresa la posizione. **Targhe e volti:** l'app propone le zone da coprire e le mostra; la
  conferma è tua, perché un riconoscimento automatico sbaglia.
- Testo: avviso se contiene targhe, telefoni o nomi.

## Revocare: che cosa si può promettere

Chi dona può chiedere la rimozione: il contributo sparisce dalle edizioni successive. **Non si possono richiamare le copie già
scaricate**, e una licenza aperta concessa resta valida per chi le ha. Va detto prima di donare, non dopo.

Per chiedere la rimozione senza un account, ogni contributo ha un codice segreto casuale, che resta nella tua app.

## Che cosa contiene un POI

| Tipo | Etichetta OpenStreetMap corrispondente |
|---|---|
| Distributore, anche GPL | `amenity=fuel`, `fuel:lpg` |
| Area sosta camper | [`tourism=caravan_site`](https://wiki.openstreetmap.org/wiki/Tag:tourism=caravan_site) |
| Campeggio | [`tourism=camp_site`](https://wiki.openstreetmap.org/wiki/Campsite) |
| Scarico | [`amenity=sanitary_dump_station`](https://wiki.openstreetmap.org/wiki/Tag:amenity=sanitary_dump_station) |
| Carico acqua | `amenity=water_point` |

Usare le stesse etichette rende possibile lo scambio e distingue i casi che contano, per esempio scarico delle nere, delle
grigie, o riservato ai clienti.

Ogni POI ha: posizione, tipo, servizi, fonte, licenza, data di verifica, numero di conferme indipendenti. Un dato vecchio si
mostra come vecchio.

## Licenze

Tre strati, in **file separati**: mescolarli creerebbe obblighi difficili da districare.

| Strato | Licenza proposta | Motivo |
|---|---|---|
| Luoghi presi da OpenStreetMap | [ODbL](https://www.openstreetmap.org/copyright/it) | è quella di origine, con attribuzione |
| Luoghi donati a SCBB | ODbL | compatibile per scambiare con OpenStreetMap |
| Recensioni e voti | CC BY 4.0 | la stessa del dataset aperto [Mangrove](https://hackernoon.com/creating-an-open-reviews-ecosystem-141827jw): si potrebbero condividere |
| Foto | CC BY 4.0, o a scelta di chi le fa | chi carica deve esserne l'autore |

- Le **opinioni** non vanno in OpenStreetMap: lì stanno i fatti verificabili. Recensioni e voti restano nel loro strato.
- Prima di inventare un sistema di recensioni conviene valutare lo [standard Mangrove](https://wiki.openstreetmap.org/wiki/Open_Reviews_Association),
  già aperto. Da verificare quanto sia attivo oggi.
- I dati MIMIT hanno licenza IODL 2.0: la compatibilità con ODbL va verificata prima di unirli.
- **Mai** copiare da app o siti di aree sosta senza un permesso scritto, nemmeno "solo le coordinate".

È una sintesi, non un parere legale. Prima della pubblicazione serve una verifica competente.

## Moderazione

Senza persone che rivedono, questa parte non deve partire.

| Si rifiuta | Esempi |
|---|---|
| Dati personali | targhe, volti, telefoni, nomi di privati |
| Luoghi da non segnalare | proprietà private, aree protette, posti fragili o dove la sosta è vietata |
| Copie | testi, foto o elenchi di altri |
| Pubblicità, insulti, vendette | recensioni in serie, ricatti ai gestori |

Un gestore può rispondere e chiedere correzioni. Ogni rifiuto ha un motivo. Le regole sono pubbliche.

Un **voto medio** si mostra solo con almeno tre recensioni, sempre insieme al loro numero.

## Dove si raccolgono

| Opzione | Pro | Contro |
|---|---|---|
| **A. Repository GitHub** | gratuito, storico pubblico, revisione già pronta | per inviare serve un account: chi non lo ha deve passare da qualcuno |
| B. Email o modulo | senza account | lavoro manuale, spam, dati personali da custodire |
| C. Servizio proprio | esperienza migliore | costi, sicurezza, obblighi legali: diventa il cloud che vogliamo evitare |
| D. Solo OpenStreetMap | comunità e regole esistenti | richiede un account OSM; niente recensioni |

**Raccomandazione:** partire da **A** con poche persone, e inviare i fatti anche a OpenStreetMap quando chi dona è d'accordo.
Un account serve solo a chi contribuisce in questo modo, mai per usare SCBB, leggere i propri dati o scaricare i POI.
Chi non vuole account può comunque scambiare file `.scbb` a mano. Chi raccoglie contributi tratta dati personali e ha
obblighi verso le persone: va chiarito prima di aprire.

## Sul dispositivo

M4 usa 4 byte per distributore, senza tipo né servizi. Per gli altri POI serve una versione 2 del formato: tipo, servizi in
bit, data di verifica e un rimando ai testi. La ricerca per celle resta valida. Le recensioni si leggono nell'app: sul
display bastano tipo, distanza e servizi.
