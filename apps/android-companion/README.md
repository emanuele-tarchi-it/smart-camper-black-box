# SCBB Companion per Android

**Versione 0.2.0, 30 dicembre 2026. Usala solo con dati di prova:** nessuno l'ha ancora usata su un telefono vero o con un
diario scritto da un M5Stack, e nessun esperto di sicurezza l'ha esaminata. [Che cosa è provato](#che-cosa-è-provato).

Funziona **da sola**, senza M5Stack, account, Internet o abbonamenti. Se hai un M5Stack apre anche il suo
[diario cifrato](../../docs/m3-privacy.md), con il codice di recupero.

## Senza M5Stack

1. "Crea il tuo diario". L'app mostra 12 parole: annotale su carta, subito o più tardi.
2. "Segna la partenza", "Segna una sosta", "Segna l'arrivo". Basta l'ora, già scritta; luogo, posizione e chilometri sono facoltativi.
3. "Aggiungi un rifornimento", anche vuoto: resta da completare. Il consumo compare solo fra due pieni con tutti i dati.
4. In "Mappa" c'è uno schizzo dei luoghi. Una cartina no: servirebbe Internet. Ogni luogo si può aprire nell'app di mappe del telefono.
5. In "File", "Salva la copia": **il diario sta solo in questo telefono**, e disinstallando l'app si perde.

Sul telefono il diario si apre senza codice. Telefono perso, cambiato o app reinstallata: "Apri un altro diario", scegli la copia, scrivi il
codice, poi "File", "Continua su questo telefono". **Scrivi lo stesso diario su un telefono solo.**

Limiti: niente registrazione automatica dei viaggi, la posizione si legge solo quando lo chiedi; una riga salvata non si cancella, si
correggono solo i dati dei rifornimenti; una sosta di 4 ore o più chiude il viaggio, come sul M5Stack.

Il file è nel [formato di M3](../../docs/m3-privacy.md#formato-versione-1), con il telefono come unico scrittore e
[due campi in più](../../docs/m3-trip-diary.md#righe-scritte-dal-telefono).

## Con un M5Stack

- Apre il file `.dia` scelto da te, inquadrando il QR, da una sua foto o con le 12 parole.
- Mostra viaggi, soste e rifornimenti, e dice se ci sono righe rovinate o mancanti.
- Completa o corregge i rifornimenti. Calcola euro/litro e, da pieno a pieno, consumo ed euro/km.
- Salva tutto in una sola [copia cifrata `.scbb`](../../docs/scbb-file.md), che si riapre qui e nell'app web.
- Esporta CSV, GPX e JSON.

**Non fa ancora:** batteria via Bluetooth (BMS e Victron: l'app lo dice e non usa il Bluetooth), registrazione automatica dei viaggi, note, soste
trasformate in rifornimenti, collegamento diretto al M5Stack.

## Installarla

Serve Android 9 o successivo.

1. Accedi a GitHub, apri *Actions*, *Android companion*, l'ultima esecuzione verde del branch.
2. In fondo, in *Artifacts*, scarica `scbb-companion-debug-apk`. È uno ZIP con l'APK, la sua impronta SHA-256 e un diario di prova.
3. Sul telefono apri lo ZIP e tocca `scbb-companion-debug.apk`.
4. Android chiede di autorizzare l'app da cui lo apri a installare app sconosciute. Autorizza, installa, poi **togli** l'autorizzazione.
5. Play Protect può avvisare che non conosce lo sviluppatore: è vero, è una versione di prova.

Dal computer, in alternativa: `adb install scbb-companion-debug.apk`.

### Provare il diario di un M5Stack, senza averlo

Nella cartella `diario-di-prova` dello ZIP ci sono `f3894d01.dia` e `codice-di-prova.txt`. Il codice è **pubblico**: non usarlo mai per un
diario vero. Devono comparire 2 viaggi, 2 soste e 3 rifornimenti, 2 da completare.

### Aggiornarla

Ogni APK della CI ha una firma diversa: Android rifiuta l'aggiornamento e bisogna prima disinstallare. **Disinstallando
si perdono il diario del telefono, se non hai una copia `.scbb` e il codice, e le correzioni, se non hai salvato il file `.scbc`.**
Il diario del M5Stack non è nell'app. Si risolve con una [firma stabile](#firma-stabile).

## Uso con il diario di un M5Stack

1. "Apri un altro diario". Copia il file dalla cartella `scbb` della microSD al telefono, o leggilo da lì con un lettore USB.
2. Scegli il file, poi il codice, poi "Apri il diario".
3. In "Rifornimenti" quelli da completare sono in cima. Quello che non sai lascialo vuoto.
4. **Salva il file di correzioni:** un avviso resta in alto finché non lo fai.

## Perché il diario non viene modificato

Il file `.dia` ha **un solo scrittore**, il M5Stack: è una [decisione di M3](../../docs/m3-privacy.md#decisioni-prese-ora-e-rinviabili). Se l'app
aggiungesse righe userebbe numeri che il M5Stack sta per usare, e un errore di scrittura potrebbe rovinare l'unica copia. Perciò i dati
aggiunti vanno in un file a parte, `<nome>-correzioni-AAAAMMGG-HHMMSS.scbc`, cifrato con lo stesso codice.

- Ogni salvataggio contiene tutte le correzioni. I file si uniscono senza doppioni; per ogni dato vale il più recente.
- L'app rifiuta di scrivere sopra un diario o un file di correzioni, e rilegge ogni file dopo averlo scritto.
- Le correzioni restano anche nell'area privata dell'app, **cifrate**, così non si perdono se Android la chiude.
- Limiti: il M5Stack non le conosce e può segnalare il rifornimento come ancora da completare. Un dato si sostituisce, non si svuota.
- Copia di sicurezza: un file `.scbb`, oppure il diario **e** le correzioni. Il codice va tenuto altrove.
- Il registro energia `.ene` si può aggiungere alla copia; qui non si legge ancora: i grafici sono nell'app web.

Il formato è lo stesso dell'app web M5 (branch `feature/m5-reader-web`), e i file passano dall'una all'altra: ogni app apre
nei test un file scritto davvero dall'altra, con dati inventati.

```text
SCBB-CORREZIONI;1;<nome del diario>
C1;<numero>;<testo sigillato>;<MAC>
```

Chiavi, cifratura e MAC sono quelli del [diario](../../docs/m3-privacy.md#formato-versione-1). Il testo è
`C1;<numero>;<ora UTC>;RD;r=…[;l=…][;c=…][;k=…][;f=…]`, come la riga [`RD`](../../docs/m3-trip-diary.md#righe-del-diario). L'ultima riga è
`C1;<numero>;<ora UTC>;FI`: se manca, il file è stato tagliato. `tools/check_files.py check` riapre i file fatti con il diario di prova.

## Privacy

| Permesso | Perché |
|---|---|
| Fotocamera | solo premendo "Inquadra il QR". Nessuna foto viene scattata o salvata. Con la foto o le parole non serve |
| Posizione, precisa o approssimativa | solo premendo "Aggiungi la posizione": una lettura, mai in sottofondo. Senza permesso si salva lo stesso |

**Non chiede Internet:** Android le impedisce di inviare dati da sola. La CI apre l'APK e fallisce se compare un altro permesso. I file si
scelgono uno alla volta con la schermata di Android, senza accesso al resto della memoria.

- Codice, chiavi e diario aperto stanno solo in memoria. Il codice di un M5Stack viene dimenticato appena il diario si apre. Quello di una copia
  fatta da un telefono resta in memoria finché è aperta, per poterla continuare.
- Il codice del **diario del telefono** è conservato, cifrato con una chiave di Android Keystore. Non chiede impronta o PIN: chi ha in mano il
  telefono sbloccato può leggere il diario e il codice.
- "Apri nelle mappe" passa quel luogo a un'altra app, che può usare Internet: la prima volta l'app avvisa.
- Nelle schermate del codice gli screenshot sono vietati. Con il diario aperto sono permessi; da Android 13 l'anteprima fra le app
  recenti è nascosta.
- I backup automatici di Android sono disattivati.
- **CSV, GPX e JSON non sono cifrati:** chi li riceve vede luoghi, orari e spese. L'app lo ricorda alla prima esportazione di ogni diario aperto e chiede ad Android di proporre
  solo memorie del telefono. Un file di correzioni si può invece salvare anche su un cloud: è cifrato.

Che cosa l'app **non** può garantire: Android e Java non assicurano la cancellazione della memoria; un telefono infetto o una tastiera
invadente possono leggere le parole (il QR evita di scriverle); la foto del QR resta nella galleria e nei suoi backup.

## Che cosa è provato

| Cosa | Come | Non dimostra |
|---|---|---|
| Formato e chiavi | vettore pubblicato di M3 e diario scritto da un'altra implementazione, PyNaCl | un diario scritto dal tuo M5Stack |
| Errori | ogni carattere di una riga cambiato, ogni taglio, righe mancanti, estranee, doppie e in disordine, codice sbagliato, altri file | |
| Correzioni ed esportazioni | andata e ritorno, riaperte da Python; GPX e JSON letti da altri programmi | Excel e le app di mappe |
| Diario del telefono | scrittura, tagli, completamenti, riaperto da PyNaCl | mesi di uso vero |
| **Schermate della 0.2.0: diario del telefono, posizione, mappa** | **la prova su emulatore è scritta; vale l'esito della CI del commit** | **tutto il resto** |
| App intera, versione 0.1.0 | emulatori Android 9 e 15: foto del QR scelta dalle immagini del telefono, parole, completamento, riapertura, scelta dei file di Android | telefoni veri |
| **QR inquadrato dal vivo** | **sull'emulatore la schermata si apre e si chiude; la lettura è provata solo su immagini generate** | **tutto il resto** |

## Compilare

Serve JDK 17; per l'APK anche l'SDK Android. Il nucleo si prova senza SDK:

```sh
cd apps/android-companion
./gradlew --configure-on-demand :core:test
python tools/check_files.py make build/demo   # serve tools/requirements-diary.txt
./gradlew :app:assembleDebug
```

```text
core/    Kotlin puro: codice, chiavi, righe, viaggi, correzioni, esportazioni, QR. Nessun codice Android
app/     schermate, scelta dei file, fotocamera
tools/   diario di prova, prova su emulatore
```

### Firma stabile

Senza una chiave la CI firma con quella di debug, nuova ogni volta. La chiave la crea e la custodisce **Emanuele**: chi la possiede può
pubblicare aggiornamenti che il telefono accetta, e se si perde non si aggiorna più. **Mai nel repository.**

```sh
keytool -genkeypair -keystore scbb-firma.p12 -storetype PKCS12 -alias scbb -keyalg RSA -keysize 4096 -validity 10000
```

Va copiata in due posti privati, con la password altrove. Poi in GitHub, *Settings*, *Secrets and variables*, *Actions*:
`SCBB_KEYSTORE_BASE64` (il file in base64), `SCBB_KEYSTORE_PASSWORD`, `SCBB_KEY_ALIAS`. La CI la usa da sola.

## Scelte

| Scelta | Perché |
|---|---|
| Kotlin e Jetpack Compose | già provati nella bozza della PR n. 9; accesso diretto a file, fotocamera e, in futuro, Bluetooth |
| Cartella nuova, non un cherry-pick della PR n. 9 | quella bozza ha un diario proprio, precedente a M3: due diari diversi confonderebbero. Riprese impalcatura Gradle, icona, colori, componenti e prova su emulatore |
| Diario del telefono nel formato di M3 | un formato solo: lo aprono già l'app web e gli strumenti per PC |
| Posizione solo a richiesta | niente servizio in sottofondo né consumo di batteria. La registrazione automatica resta nella PR n. 9 |
| BMS e Victron rimandati | mai provati su un telefono vero, e richiederebbero il Bluetooth. Il codice resta nelle PR n. 9 e 10 |
| libsodium, tramite Lazysodium | la stessa libreria del firmware: nessun algoritmo scritto qui |
| Stesse regole ed esportazioni di M5 web | un solo formato delle correzioni |
| Il codice di un M5Stack non viene conservato | [M3](../../docs/m3-privacy.md#custodia-del-codice-sul-telefono) lo prevede con impronta e Keystore: più comodo, ma è un segreto in più da difendere |

## Da verificare su un telefono

- [ ] Installazione e diario di prova dello ZIP.
- [ ] Diario nuovo: partenza, rifornimento vuoto completato dopo, arrivo, riavvio del telefono, riapertura.
- [ ] Posizione all'aperto e al chiuso; permesso negato; solo posizione approssimativa.
- [ ] Copia `.scbb`, disinstallazione, reinstallazione, "Continua su questo telefono".
- [ ] QR inquadrato dal display del M5Stack e da una foto, con un diario di prova.
- [ ] File letto da un lettore USB di microSD.
- [ ] Completamento, salvataggio, disinstallazione, reinstallazione, riapertura con il file `.scbc`.
- [ ] CSV in Excel, GPX in un'app di mappe.
- [ ] Un viaggio vero corrisponde al ricordo.

## Crediti

Ideato e creato da **Emanuele Tarchi**. Codice e documenti scritti con assistenza AI (Claude). Licenza GPL-3.0-or-later, come il resto del
progetto. Componenti compatibili: libsodium (ISC), Lazysodium (MPL-2.0), JNA, ZXing, AndroidX e Kotlin (Apache-2.0). I testi sono nell'app, in
"Licenze e componenti".
