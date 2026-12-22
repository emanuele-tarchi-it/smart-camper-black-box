# SCBB Mobile per Android

**Prima bozza, 22 dicembre 2026.** Trasforma il telefono in un nodo SCBB: legge la batteria, conta i chilometri, segna soste e
rifornimenti, esporta un file `.scbb`. Funziona senza l'hardware dedicato, senza account e senza rete.

> **Non è ancora stata provata su un telefono, un BMS, un GPS o un viaggio veri.** Compila, supera i test e funziona su due
> emulatori con dati inventati. La differenza è spiegata in [Che cosa è provato](#che-cosa-è-provato).

Non è un apparecchio di sicurezza e non va usata mentre guidi.

## Che cosa fa

| Schermata | Funziona | Manca |
|---|---|---|
| **Stato** | BMS, GPS, viaggio in corso, pulsanti grandi | |
| **Batteria** | ricerca e scelta del BMS, carica, Ah, tensione, corrente, potenza, temperature, celle, età dei dati, avvisi, energia delle ultime 24 ore | grafici, profili di batteria |
| **Viaggio** | avvio e arresto a mano, chilometri con filtro anti tremolio, soste candidate, odometro stimato con correzione | mappa, traccia GPX, partenza automatica |
| **Carburante** | un tocco per segnare, dati dopo, elenco in sospeso, €/l, consumo da pieno a pieno | trasformare una sosta in rifornimento |
| **Diario** | elenco, note, esportazione `.scbb` cifrata, apertura di un file `.scbb` | unire un file al diario, foto |
| **Privacy** | scelta su come salvare le posizioni, permessi spiegati, log da copiare, cancellazione | cancellare una sola riga |

**Non fa ancora:** collegarsi al M5Stack, aggiornare firmware o luoghi, backup automatici, recensioni, iPhone.

I calcoli non inventano: niente consumo se manca un dato, niente energia nei minuti senza collegamento, niente chilometri
quando il GPS manca a lungo. Le schermate sono descritte in [docs/screens.md](docs/screens.md).

## Installare l'APK di prova

Serve un telefono con **Android 9 o successivo**, meglio se non è quello principale.

1. Apri la pull request su GitHub **dopo aver fatto accesso**, poi *Checks* → *Android* → *Summary*.
2. In fondo, in *Artifacts*, scarica `scbb-mobile-debug-apk`. È uno ZIP: contiene l'APK e la sua impronta SHA-256.
3. Apri lo ZIP sul telefono e tocca `scbb-mobile-debug.apk`.
4. Android chiede di autorizzare l'app da cui lo apri (browser o gestore file) a installare app sconosciute. Autorizza, installa,
   poi **togli** l'autorizzazione.
5. Play Protect può avvisare che non conosce lo sviluppatore: è vero, è una versione di prova.

Dal computer, in alternativa: `adb install scbb-mobile-debug.apk`.

**Prima di installare una versione successiva esporta i dati.** Ogni APK di prova è firmato con una chiave diversa: Android
rifiuta l'aggiornamento e bisogna disinstallare, cancellando il diario. Si risolve con una chiave stabile, vedi
[docs/decisions.md](docs/decisions.md#4-distribuzione).

Per la prima prova segui [docs/first-test.md](docs/first-test.md).

## Permessi

| Permesso | Perché | Quando |
|---|---|---|
| Bluetooth: cercare e collegarsi | trovare e leggere il BMS | quando premi *Cerca BMS* |
| Posizione esatta, **mentre usi l'app** | chilometri e soste; fino ad Android 11 serve anche per la ricerca Bluetooth | quando avvii un viaggio |
| Notifiche | mostrare che registra, con il pulsante per fermare | quando avvii un viaggio |
| Servizio in primo piano, telefono sveglio | continuare a schermo spento | solo durante viaggio o collegamento al BMS |

Non chiede **Internet**, né la posizione "sempre". La CI apre l'APK e fallisce se compaiono.

## Limiti da conoscere

- **Un collegamento alla volta.** Se SCBB, il M5Stack o l'app originale sono collegati al BMS, gli altri non lo vedono.
- **Telefoni che chiudono le app.** Alcuni produttori fermano anche ciò che ha una notifica. Se succede, l'app lo dichiara e
  chiede se riprendere: non può riaccendere il GPS da sola. Può aiutare escluderla dal risparmio energetico.
- **Consumo del telefono.** GPS e Bluetooth tengono sveglio il processore. Non misurato: in viaggio tienilo in carica.
- **Caldo.** Un telefono lasciato acceso e in carica nel camper al sole può spegnersi e rovinare la batteria. Per l'uso fisso
  resta più adatto un hardware dedicato.
- **Precisione.** Ogni telefono ha un GPS diverso. L'odometro è una stima e conta solo i viaggi registrati.
- **La notifica** mostra chilometri e carica anche a telefono bloccato, mai la posizione.
- **Cancellare** distrugge la chiave delle posizioni cifrate. Per ciò che era in chiaro la memoria flash non dà garanzie.

## Compilare

Serve JDK 17 e l'SDK Android; il resto lo scarica Gradle.

```sh
cd apps/android
./gradlew :core:test          # nucleo, senza telefono
./gradlew :app:assembleDebug  # app/build/outputs/apk/debug/app-debug.apk
```

```text
apps/android/
├── core/    Kotlin puro: JBD, distanza, diario, energia, .scbb, age. Nessun codice Android
├── app/     schermate, Bluetooth, GPS, servizio, Keystore
├── tools/   prova su emulatore
└── docs/    decisioni, schermate, prima prova, prossimi passi
```

## Che cosa è provato

| Cosa | Come | Non dimostra |
|---|---|---|
| Lettura JBD | frame inventati e pubblicati: interi, spezzati in ogni punto, alterati bit per bit | che il tuo BMS risponda così |
| Distanza e soste | percorsi inventati, otto ore di tremolio simulato | la precisione del tuo telefono |
| Diario | scrittura interrotta in ogni punto | il comportamento a memoria piena |
| Cifratura | 24 vettori ufficiali di age, alterazione di ogni byte; file scambiati nei due sensi con il programma `age` 1.1.1 | una revisione di sicurezza, che **non** c'è stata |
| App intera | emulatori Android 9 e 15 con batteria e percorso finti, fino alla cancellazione dei dati | telefoni veri |
| **Collegamento Bluetooth** | **solo compilato: l'emulatore non ha un BMS** | **tutto da provare** |

## Crediti

Ideazione, direzione, integrazione e prove hardware: Emanuele Tarchi. Codice e documenti scritti con assistenza AI (Claude).
Licenza GPL-3.0-or-later, come il resto del progetto.
