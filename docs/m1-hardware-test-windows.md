# Prova di M1 da Windows

I passi da 1 a 5 riportano la **procedura realmente usata** da Emanuele Tarchi il 23 dicembre 2026 per la
[prova riuscita](m1-hardware-results.md), con gli stessi comandi e lo stesso ordine.
Alternative e aggiunte **non verificate su Windows** sono raccolte solo [in fondo](#integrazioni-non-verificate-su-windows).

Servono: M5Stack Core Basic, cavo USB **dati**, batteria servizi accesa. La prima compilazione scarica diverse centinaia di MB:
meglio farla a casa. Tutti i comandi vanno in PowerShell.

| Percorso | Contenuto |
|---|---|
| `C:\vanlibre` | cartella di lavoro |
| `C:\vanlibre\venv` | ambiente Python con PlatformIO |
| `C:\vanlibre\pio` | strumenti scaricati da PlatformIO (`PLATFORMIO_CORE_DIR`) |
| `C:\vanlibre\scbb` | repository |
| `C:\vanlibre\logs` | log della prova, fuori dal repository |

## 1. Git e Python

```powershell
winget source update
winget install --id Git.Git -e --source winget --accept-source-agreements --accept-package-agreements
winget install --id Python.Python.3.12 -e --source winget --accept-source-agreements --accept-package-agreements
```

Le due opzioni `--accept-…` accettano le condizioni della sorgente e dei pacchetti senza chiederlo.

**Chiudi e riapri PowerShell** prima di continuare.

## 2. Cartella di lavoro e PlatformIO

```powershell
New-Item -ItemType Directory -Force C:\vanlibre | Out-Null
cd C:\vanlibre
$env:PLATFORMIO_CORE_DIR = "C:\vanlibre\pio"
py -3.12 -m venv venv
.\venv\Scripts\python -m pip install platformio==6.1.19
```

> **`PLATFORMIO_CORE_DIR` vale solo per la finestra aperta.** Se riapri PowerShell, impostala di nuovo prima di usare `pio`:
>
> ```powershell
> $env:PLATFORMIO_CORE_DIR = "C:\vanlibre\pio"
> ```

## 3. Codice e compilazione

```powershell
git clone -b feature/m1-bms-display https://github.com/emanuele-tarchi-it/smart-camper-black-box.git scbb
cd scbb
..\venv\Scripts\pio run -e m5stack-core
```

Risultato della prova: `SUCCESS`, RAM statica 12,6%, flash 26,5%.

I **test nativi sono stati saltati** su Windows: li aveva già eseguiti la CI e avrebbero richiesto un compilatore aggiuntivo.

## 4. Porta e caricamento

Con il M5Stack collegato, sempre da `C:\vanlibre\scbb`:

```powershell
..\venv\Scripts\pio device list
..\venv\Scripts\pio run -e m5stack-core -t upload --upload-port COM3
```

**`COM3` era la porta su quel PC in quella prova, e può cambiare.** Usa quella che `device list` mostra per il tuo M5Stack; nella prova
il chip USB era un CH9102.

Risultato della prova: hash verificato, `SUCCESS`.

## 5. Log e prova con il BMS

Prima chiudi l'app del BMS e spegni il Bluetooth del telefono: il BMS accetta una sola connessione. Porta il M5Stack vicino alla
batteria, poi:

```powershell
cd C:\vanlibre
.\venv\Scripts\pio device monitor -p COM3 -b 115200 -f default -f log2file
```

Anche qui metti la tua porta al posto di `COM3`. Si esce con `Ctrl+C`.

Il monitor è stato avviato da `C:\vanlibre`, quindi il log è finito in `C:\vanlibre\logs`, fuori dal repository.

Aspetta `CONNESSO`, annota i valori e confrontali con l'app: la tabella è al
[punto 6 della guida Mac](m1-hardware-test.md#6-log-e-prova-con-il-bms). Le righe `DATI` compaiono ogni 30 secondi circa anche se il
display si aggiorna molto più spesso: [è voluto](m1-hardware-results.md#due-osservazioni-sul-log).

## Prima di condividere il log

Il log originale contiene la coda degli indirizzi Bluetooth dei dispositivi vicini: **non pubblicarlo**. Su una copia:

- togli tutte le righe `SCAN`;
- maschera la coda del BMS nella riga `BMS TROVATO`, per esempio con `..xx:xx`;
- rileggi tutto prima di inviarlo.

Anche `pio device list` può mostrare il numero di serie del chip USB (`SER=`): non pubblicarlo.

## Integrazioni non verificate su Windows

Questi passi **non** fanno parte della prova del 23 dicembre.

- **Porta assente:** prova un altro cavo USB dati, poi il driver CH9102 dalla
  [pagina M5Stack](https://docs.m5stack.com/en/core/basic).
- **Caricamento che fallisce:** da `C:\vanlibre\scbb`, a velocità ridotta:

  ```powershell
  ..\venv\Scripts\pio run -e m5stack-core-slow -t upload --upload-port COM3
  ```

- **Backup del firmware già presente:** facoltativo, descritto al
  [punto 4 della guida Mac](m1-hardware-test.md#4-backup-del-firmware-attuale-facoltativo). Comandi e percorsi vanno adattati.
- **Altri problemi:** [tabella dei sintomi](m1-hardware-test.md#sintomi), scritta per il Mac.
