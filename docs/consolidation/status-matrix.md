# Matrice dello stato

> **Fotografia del 22 dicembre 2026, superata.** Da allora M1-M4 sono state provate, in tutto o in parte, su un M5Stack reale. La regola in fondo alla pagina resta valida. Stato di oggi: [roadmap](../roadmap.md).


**22 dicembre 2026. Nessuna funzione è stata provata su hardware reale.** La prima colonna è vuota di proposito.

| Livello | Significato |
|---|---|
| **1. Hardware** | ha funzionato su dispositivi veri, con data e risultato scritti |
| **2. Emulato** | l'app gira su un telefono simulato, con dati inventati |
| **3. Test sintetico** | la logica supera test con dati inventati o esempi pubblicati |
| **4. Compilato** | il codice si compila, ma nessun test ne esegue questa parte |
| **5. Progettato** | esiste solo un documento |

| Parte | 1. Hardware | 2. Emulato | 3. Test sintetico | 4. Compilato | 5. Progettato | PR |
|---|---|---|---|---|---|---|
| **BMS JBD:** lettura dei frame | ❌ | | ✅ | | | 1, 4 |
| **BMS JBD:** collegamento Bluetooth ESP32 | ❌ | | logica dei tentativi | ✅ | | 1, 4 |
| **Display M5Stack** | ❌ | | testi; immagini disegnate su PC | ✅ | | 1-6 |
| **GPS:** lettura NMEA, distanza, odometro | ❌ | | ✅ | | | 5 |
| **GPS:** modulo e pin | ❌ modulo da identificare | | | ✅ spento di norma | | 5 |
| **microSD** | ❌ | | scheda **simulata** | ✅ | | 6 |
| **Diario firmware:** viaggi, soste, rifornimenti | ❌ | | ✅ | | | 6 |
| **Distributori:** ricerca | ❌ | | ✅ | | non inclusa nel firmware | 7 |
| **POI collaborativi** | ❌ | | | | ✅ | 8 |
| **LoRa** | ❌ | | | | solo studio | 8 |
| **`.scbb`:** specifica | ❌ | | esempi controllati | | ✅ bozza 0.0 | 8 |
| **`.scbb`:** esportazione e lettura | ❌ | ✅ Android 9 e 15 | ✅ | | | 9 |
| **Android:** diario, energia, cifratura | ❌ | ✅ | ✅ | | | 9 |
| **Android:** GPS e schermo spento | ❌ | percorso **finto** | filtro | | | 9 |
| **Android:** Bluetooth verso il BMS | ❌ | | parser e tempi | ✅ | | 9 |
| **Victron:** decodifica annunci | ❌ | | ✅ | | | 10 |
| **Victron:** ricezione Bluetooth | ❌ | | | | ✅ | 10 |
| **Victron:** custodia della chiave | ❌ | | | | ✅ | 10 |
| **Consumo e alimentazione** | ❌ | | | | [checklist](electrical-installation.md) | |
| **Kit ufficiali** | ❌ | | | | criteri proposti | 11 |

## Test automatici

| Insieme | Test | Dove |
|---|---|---|
| Firmware | 111 | PR n. 7 e 8 |
| Nucleo Android | 58, più 2 prove su emulatore | PR n. 9 |
| Decoder Victron | 23 | PR n. 10 |

I 192 test controllano la logica con dati **inventati**. Dicono che il codice fa ciò che abbiamo capito, non che abbiamo capito bene.

## Che cosa può smentirci

- **Il BMS vero.** Risposte diverse, una password, tempi più lunghi. Colpirebbe insieme firmware e Android, che usano la stessa
  interpretazione del protocollo.
- **Un solo BMS** non rappresenta gli altri JBD.
- **Bluetooth, microSD e display insieme** su un ESP32: mai visti funzionare insieme.
- **Il tempo.** Nessuna prova dura più di qualche minuto.

## Regola per salire di livello [P]

"Provato su hardware" si scrive solo con: data, dispositivo e versione, commit, che cosa si è confrontato, risultato, chi l'ha fatto. Vale
per **quel** modello. Un test verde, un APK o un'immagine non bastano mai.
