# Prova di M1 da Windows

È la strada usata per la [prova riuscita del 23 dicembre 2026](m1-hardware-results.md).

**Confermati da quella prova:** `winget` con sorgente indicata, ID `Git.Git`, ambiente `C:\vanlibre`, PlatformIO 6.1.19,
chip CH9102 su `COM3`, monitor con `log2file`, log nella cartella `logs`.
**Il resto dei comandi** completa la guida e non è stato ricontrollato riga per riga su Windows.

Servono: M5Stack Core Basic, cavo USB **dati**, batteria servizi accesa. Il primo avvio scarica diverse centinaia di MB:
meglio farlo a casa. Tutti i comandi vanno in PowerShell.

## 1. Preparazione, una volta sola

```powershell
winget install --id Git.Git --exact --source winget
winget install --id Python.Python.3.12 --exact --source winget
```

`--source winget` evita che la ricerca passi anche dal Microsoft Store; `--exact` installa solo il pacchetto con quell'ID.
Se Python 3 c'è già, salta la seconda riga.

**Chiudi e riapri PowerShell**, poi crea l'ambiente:

```powershell
py -m venv C:\vanlibre
C:\vanlibre\Scripts\python.exe -m pip install platformio==6.1.19
C:\vanlibre\Scripts\pio.exe --version
```

Il percorso corto, senza spazi né accenti, evita problemi con gli strumenti di compilazione. Chiamando `pio.exe` per intero non
serve attivare l'ambiente né cambiare i permessi degli script di PowerShell.

## 2. Codice e compilazione

```powershell
cd $HOME
git clone https://github.com/emanuele-tarchi-it/smart-camper-black-box.git
cd smart-camper-black-box
git checkout feature/m1-bms-display
C:\vanlibre\Scripts\pio.exe run -e m5stack-core
```

Atteso: `SUCCESS`, RAM intorno al 12,6% e flash al 26,5%. I test nativi richiedono un compilatore C++ per PC: su Windows si
possono saltare, li esegue la CI.

## 3. Porta COM

Collega il M5Stack:

```powershell
C:\vanlibre\Scripts\pio.exe device list
```

Cerca la porta che compare solo a M5Stack collegato, per esempio `COM3` con descrizione CH9102. **Il numero può cambiare**: nei
comandi sotto metti il tuo. Se non compare, prova un altro cavo, poi il driver CH9102 dalla
[pagina M5Stack](https://docs.m5stack.com/en/core/basic).

L'elenco può mostrare il numero di serie del chip USB (`SER=`): non pubblicarlo.

Il backup del firmware presente è facoltativo: vedi il [punto 4 della guida Mac](m1-hardware-test.md#4-backup-del-firmware-attuale-facoltativo).

## 4. Caricamento

```powershell
C:\vanlibre\Scripts\pio.exe run -e m5stack-core -t upload --upload-port COM3
```

Atteso: `Hash of data verified`, poi `SUCCESS`. Se fallisce, usa `-e m5stack-core-slow` al posto di `-e m5stack-core`.

## 5. Prova e log

1. Chiudi del tutto l'app del BMS e spegni il Bluetooth del telefono: il BMS accetta una sola connessione.
2. Porta il M5Stack vicino alla batteria.
3. Dalla cartella del repository avvia il monitor:

   ```powershell
   C:\vanlibre\Scripts\pio.exe device monitor --port COM3 --baud 115200 --filter log2file
   ```

   `log2file` salva una copia nella cartella `logs`. Git ignora i file `.log`, quindi non finiscono nei commit.
   Si esce con `Ctrl+C`.
4. Aspetta `CONNESSO`, annota i valori, poi segui tabella e controlli al
   [punto 6 della guida Mac](m1-hardware-test.md#6-log-e-prova-con-il-bms).

Le righe `DATI` compaiono ogni 30 secondi circa anche se il display si aggiorna molto più spesso:
[è voluto](m1-hardware-results.md#due-osservazioni-sul-log).

## 6. Prima di condividere il log

L'originale contiene la coda degli indirizzi Bluetooth dei dispositivi vicini. **Non pubblicarlo.** Lavora su una copia:

- togli tutte le righe `SCAN`;
- maschera la coda del BMS nella riga `BMS TROVATO`, per esempio con `..xx:xx`;
- rileggi tutto prima di inviarlo.

Per i problemi più comuni vedi la [tabella dei sintomi](m1-hardware-test.md#sintomi).
