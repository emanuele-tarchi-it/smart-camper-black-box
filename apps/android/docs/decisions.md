# Scelte tecniche

Scelte provvisorie della prima bozza. Decide Emanuele.

## 1. Kotlin nativo o Flutter

| | Kotlin + Jetpack Compose | Flutter |
|---|---|---|
| Bluetooth, GPS, servizio a schermo spento | accesso diretto, documentazione ufficiale | tramite componenti di terzi o codice Kotlin comunque |
| iPhone | da riscrivere l'interfaccia; il nucleo si può riusare con Kotlin Multiplatform | un'interfaccia sola |
| Dipendenze da controllare | poche, quasi tutte di Google | motore, linguaggio e plugin in più |
| Rischio | due app se arriva iOS | un plugin abbandonato blocca la parte più delicata |

**Scelta: Kotlin.** Le parti difficili sono proprio Bluetooth e registrazione a schermo spento, che su iOS andrebbero riviste
in ogni caso. Il modulo `core` non contiene codice Android: è la parte che si potrà riusare. Oggi usa però librerie Java per
ZIP e cifratura, da sostituire se si passa a iOS.

Dipendenze dell'app: Compose e Activity di AndroidX. GPS dal sistema, senza Google Play Services: funziona anche sui telefoni
che non li hanno.

## 2. Dove stanno i dati

| Opzione | Pro | Contro |
|---|---|---|
| **A. File a sola aggiunta**, una riga JSON con controllo CRC | stesso modello del firmware e di `.scbb`; una scrittura interrotta rovina al massimo l'ultima riga; leggibile senza strumenti | si rilegge tutto all'avvio; ricerche lente con molti dati |
| B. Room (SQLite) | ricerche veloci, migrazioni guidate | una dipendenza e uno schema in più; conversione da e verso `.scbb` |

**Scelta: A**, con un file di energia al mese. **Da rivedere** se l'apertura supera il secondo dopo mesi d'uso: non è stato misurato.

## 3. Cifratura

**Sul telefono.** Posizioni e note sono cifrate con AES-256-GCM. La chiave è protetta dal Keystore di Android e non esce dal
telefono. Date, chilometri, litri ed energia restano in chiaro nell'area privata dell'app. I backup automatici di Android sono
disattivati.

**Nel file esportato.** Tutto il diario va in `vault/diary.age`, nel formato [age](https://c2sp.org/age) con passphrase. Si apre
anche senza SCBB: `age -d vault/diary.age`.

| Contenuto | Cifrato (consigliato) | Senza dati sensibili | Tutto in chiaro |
|---|---|---|---|
| Energia; rifornimenti con data, senza posizione | leggibili | leggibili | leggibili |
| Viaggi, soste, note, posizioni | nel vault | assenti | **leggibili**, con avviso e conferma |

- HMAC-SHA256 e ChaCha20-Poly1305 sono quelli del sistema. Contenitore age, HKDF e `scrypt` sono scritti qui, perché una
  libreria age per Android pronta e controllata va ancora valutata. I vettori ufficiali passano, ma **serve una revisione
  esterna** prima di affidarci dati importanti.
- `scrypt` usa il livello 16, 64 MB di memoria: il 18, usato dal programma `age`, ne chiede 256, troppi per molti telefoni.
  Una passphrase debole resta debole: per questo l'app chiede almeno 12 caratteri.
- La specifica prevede che il dispositivo scriva con una chiave pubblica e l'app tenga la privata. Qui c'è solo la passphrase:
  le chiavi arrivano quando il telefono dovrà leggere i vault del M5Stack.

## 4. Distribuzione

| Canale | Pro | Contro |
|---|---|---|
| **APK dalla CI** (oggi) | niente account, ogni versione è legata al codice | installazione manuale, serve accesso a GitHub, firma diversa ogni volta |
| APK firmato nelle *Releases* | aggiornabile, pubblico | una chiave da custodire: se si perde, gli aggiornamenti finiscono |
| F-Droid | adatto a un progetto GPL, compilato da terzi | tempi di revisione, requisiti da verificare |
| Play Store | il più semplice per chi installa | account, identità, requisiti sui permessi di posizione |

**Raccomandazione:** APK dalla CI per la prima prova, poi APK firmato con una chiave di Emanuele. La chiave **non** va nella repo.

**Verifica degli sviluppatori.** Dal 30 settembre 2026 Google limita le app di sviluppatori non registrati in Brasile, Indonesia,
Singapore e Thailandia, e prevede di [estendere la regola a tutti nel 2027](https://developer.android.com/developer-verification).
Resteranno possibili l'installazione con ADB e un [percorso avanzato](https://developer.android.com/developer-verification/guides/faq);
per gli hobbisti esiste un account gratuito limitato a 20 dispositivi. In Italia oggi non risulta ancora attiva.

## 5. Differenze dalla bozza `.scbb`

Da riportare nella specifica quando la PR n. 8 sarà unita. La versione scritta è `0.1.0`, dichiarata sperimentale.

| Differenza | Perché |
|---|---|
| Riga `stop.end` con `ref` e `minutes`; `trip.end` ha `ref` | l'arrivo si salva subito; le correzioni sono righe nuove |
| Con vault, `diary.jsonl` contiene solo i rifornimenti senza posizione | le date di viaggi e soste dicono quando sei via |
| `LEGGIMI.txt` spiega se il file è cifrato | chi lo riceve non ha l'app |
| Niente `days.csv`, `sessions.jsonl`, tracce, foto, luoghi | non ancora raccolti |

## 6. Android a schermo spento

La posizione usa un [servizio in primo piano](https://developer.android.com/develop/background-work/services/fgs/restrictions-bg-start)
avviato con l'app aperta: Android non permette di avviarlo di nascosto senza il permesso "sempre". SCBB non chiede quel permesso.
Conseguenza accettata: se il sistema chiude l'app, il viaggio si interrompe e lo si vede alla riapertura.
