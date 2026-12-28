# Formato `.scbb`: proposta

**Stato: bozza 0.0, da discutere. Nessun programma la implementa.** Le prime versioni saranno dichiarate instabili.

## Perché

Emanuele viene dalla subacquea, dove ogni computer ha avuto il suo formato e la sua app. UDDF nasce per scambiare immersioni
tra programmi diversi, ed è letto e scritto da varie applicazioni. Il mondo camper può evitare quella frammentazione
partendo da un formato comune, prima che ognuno faccia il suo.

Dall'esperienza UDDF prendiamo anche gli avvertimenti. In [una discussione degli utenti di Subsurface][subsurface] un
apparecchio esportava la pressione dell'ossigeno in un campo con un nome diverso dalla specifica, e il valore andava
perso; nella stessa discussione si racconta di un'estensione dello schema forse mai pubblicata. Tre conseguenze:

1. un **validatore** ufficiale, gratuito, da usare prima di dichiararsi compatibili;
2. **file campione** con il risultato atteso;
3. un posto previsto per le **estensioni**, e un modo semplice per farle entrare nella versione successiva.

[subsurface]: https://groups.google.com/g/subsurface-divelog/c/8Evi2t7WHBk

## Che cos'è

Un file `.scbb` è uno **ZIP** con un nome diverso: cambiando l'estensione in `.zip` si apre ovunque.

| Opzione | Pro | Contro |
|---|---|---|
| **A. ZIP con testo dentro** | si apre senza programmi speciali; foto incluse; un blocco rovinato non perde tutto | non si modifica sul posto |
| B. Un solo XML, come UDDF | un formato unico, schemi maturi | pesante per mesi di campioni; foto fuori |
| C. Database SQLite | veloce, robusto | non si legge con un editor di testo |

**Raccomandazione: A.** Sulla microSD vivono gli stessi file, sciolti: lo ZIP si crea esportando.

```text
viaggio-esempio.scbb
├── manifest.json          versione, contenuto, impronte
├── LEGGIMI.txt            che cos'è e come aprirlo
├── profile.json           veicolo, batteria, hardware (senza targa né indirizzi Bluetooth)
├── diary.jsonl            viaggi, soste, rifornimenti, note
├── energy/2026-06.jsonl   campioni; sessions.jsonl, days.csv
├── poi.jsonl              luoghi e recensioni personali
├── tracks/…gpx            tracciati
├── media/…                foto e indice
└── vault/…age             dati sensibili, cifrati
```

| Contenuto | Formato | Perché |
|---|---|---|
| Fatti ed eventi | JSONL, una riga per fatto | si aggiunge in fondo, una riga rotta non rovina le altre |
| Tabelle | CSV, UTF-8, virgola, punto decimale | si apre in un foglio di calcolo |
| Tracciati | GPX | letto da quasi ogni app di mappe |
| Foto | file originali | nessuna conversione |

## Regole di scrittura

- Tempo in secondi UTC, più il fuso locale quando è noto. Sconosciuto è `null`, mai zero o una data finta.
- Unità fisse, una per grandezza: Ah, V, A, Wh, °C, metri, litri. L'unità è nella specifica e nello schema.
- Coordinate WGS84 in gradi decimali.
- Ogni dato derivato dichiara la provenienza: `measured`, `manual`, `estimated`, `inferred`, `unknown`.
- Ogni evento ha un identificativo casuale: due file si possono unire senza doppioni.
- Una correzione è una riga nuova che rimanda alla precedente.

## Manifest

```json
{
  "format": "scbb",
  "version": "0.1.0",
  "created": 1800000000,
  "generator": {"name": "esempio", "version": "0.0"},
  "files": [
    {"path": "diary.jsonl", "sha256": "…", "bytes": 1234, "privacy": "private"},
    {"path": "vault/diary.age", "sha256": "…", "bytes": 5678, "privacy": "encrypted"}
  ],
  "extensions": ["x-esempio"]
}
```

L'impronta SHA-256 rivela un file rovinato, **non** uno manomesso di proposito: chi cambia il file può cambiare anche
l'impronta. Per quello serve una firma, da valutare più avanti.

## Versioni e compatibilità

| Cambiamento | Versione | Chi legge |
|---|---|---|
| Correzione del testo | 1.0.**x** | nessuna differenza |
| Campo o tipo nuovo, facoltativo | 1.**x**.0 | ignora ciò che non conosce |
| Significato cambiato o tolto | **x**.0.0 | serve una migrazione |

- Chi modifica un file **conserva i campi che non riconosce**.
- Le estensioni iniziano con `x-` e il nome di chi le usa.
- Una migrazione crea un file nuovo e non tocca mai l'originale.
- I programmi continuano a leggere tutte le versioni maggiori precedenti.
- Percorsi con `..`, assoluti o doppi vanno rifiutati, come gli archivi che si espandono oltre un limite: un file ricevuto
  da altri è un dato non fidato.

"Compatibile `.scbb`" si può dire solo se il validatore passa sui file campione.

## In chiaro e nel vault

Qui due obiettivi si scontrano: "dati sempre leggibili" e "viaggi visibili solo al proprietario". Una microSD rubata con il
diario in chiaro mostra dove dormi e quando sei via.

| Classe | Esempi | Dove |
|---|---|---|
| Pubblica | luoghi donati | in chiaro |
| Privata | energia, spese, rifornimenti senza posizione | in chiaro, sul proprio dispositivo |
| Sensibile | posizioni e orari, tracciati, foto, note, documenti | **vault cifrato, di norma** |

**Deciso:** i dati sensibili vanno nel vault di norma. Alla prima configurazione si può scegliere esplicitamente di tenerli
leggibili. Il proprietario può **sempre** riesportare tutto in chiaro. Vedi [V1](vision-decisions.md).

**Che cosa c'è già:** il diario di M3 è cifrato e in sola scrittura, con un formato proprio basato su libsodium, non age:
[m3-privacy.md](m3-privacy.md). Il testo che segue è il progetto di `.scbb`, scritto prima. Se unire i due schemi è da decidere.

### Cifratura

[age](https://github.com/C2SP/C2SP/blob/main/age.md), specifica pubblica con più implementazioni libere. Usa X25519 e
ChaCha20-Poly1305. Nessun algoritmo inventato da noi.

- **Il dispositivo possiede solo la chiave pubblica:** scrive nel vault ma non può rileggerlo. Rubarlo non apre i viaggi
  passati. Le posizioni recenti, non ancora chiuse nel vault, restano invece esposte.
- **La chiave privata** sta nell'app, protetta da una frase.
- L'M5Stack Core Basic non può aprire un vault protetto direttamente da frase: con i parametri dell'esempio nella specifica
  age (`scrypt`, livello 18) servono circa 256 MB di memoria, e lui ha 520 KB. È un altro motivo per la chiave pubblica.
- Da verificare: prestazioni e librerie sull'ESP32. **Non è stato provato nulla.**

### Se perdi la chiave

Alla creazione l'app genera un **foglio di recupero** da stampare, con la chiave in parole e un codice QR, e chiede di
riscriverne due parole. Il testo sarà questo, senza giri di parole:

> Se perdi la frase e il foglio, questi dati non li recupera nessuno. Nemmeno noi.

## Convertitori

| Da / verso | Contenuto | Note |
|---|---|---|
| diario cifrato di M3 → `diary.jsonl` | diario | nell'app, con il codice di recupero |
| → CSV | rifornimenti, energia | per foglio di calcolo |
| ↔ GPX | tracciati e luoghi | perde ciò che GPX non prevede |
| → GeoJSON | luoghi | per mappe |

Ogni convertitore elenca che cosa perde.

## App compagna

Locale, gratuita, senza account. Apre file, non si collega a un servizio.

| Funzione | Prima versione |
|---|---|
| Aprire e verificare un file `.scbb` o una microSD | sì |
| Grafici energia, elenco viaggi | sì |
| Completare rifornimenti, note, soste | sì |
| Esportare CSV e GPX | sì |
| Vault e foglio di recupero | seconda |
| Backup, scegliendo la destinazione | seconda |
| Recensioni, foto, contributi ai POI | con M7 |
| Aggiornare POI e firmware | dopo, con verifica della firma |

| Opzione | Pro | Contro |
|---|---|---|
| **A. Una pagina web salvata in locale** | niente da installare, funziona ovunque, sorgente leggibile | accesso ai file limitato su telefono; niente aggiornamento firmware ovunque |
| B. App per computer | accesso completo a file e USB | una per sistema, firma e distribuzione |
| C. App per telefono | sempre con te | negozi, account sviluppatore, più lavoro |

**Raccomandazione:** A come visualizzatore, B quando serviranno firmware e vault, C solo se la usano in molti. La pagina non
deve caricare nulla da Internet, e un test automatico lo controlla.

## Licenza della specifica

Il codice resta GPL-3.0-or-later. Per il testo della specifica e gli schemi conviene una licenza che **chiunque** possa
usare, anche un produttore: un formato protetto troppo non diventa comune. Proposta: CC BY 4.0 per il testo, CC0 per schemi
e file campione. Decide Emanuele.

## Passi

1. Schemi JSON e tre file campione inventati: vuoto, tipico, rovinato.
2. Validatore da riga di comando.
3. Convertitore dal diario di M3, dentro l'app M5.
4. Visualizzatore.
5. Versione 1.0 solo dopo mesi di uso reale e almeno un secondo programma, scritto da altri, che la legge.
