# Prova hardware di M1b da Windows

**Eseguita il 25 dicembre 2026** sul commit `29676ab`: [esito](m1b-hardware-results.md). Le caselle restano vuote per ripeterla.

Riusa l'ambiente già pronto in `C:\vanlibre` ([come è stato creato](m1-hardware-test-windows.md)).

## Regole di sicurezza

- SCBB invia al BMS solo le richieste di lettura `0x03` e `0x04`. Non esiste un comando per modificarlo.
- Nell'app del BMS **guarda soltanto**: non cambiare parametri.
- **Non usare gli interruttori MOS di carica e scarica**, né per la prova né per mettere a riposo la batteria.
- Non provocare protezioni e non staccare cavi della batteria, del BMS o del suo modulo Bluetooth.
- Prova a camper fermo.

## 1. Compilazione e caricamento

Chiudi eventuali monitor aperti. In PowerShell:

```powershell
$env:PLATFORMIO_CORE_DIR = "C:\vanlibre\pio"
cd C:\vanlibre\scbb
git status --short
git fetch origin
git switch feature/m1b-bms-robustness
git pull --ff-only
git log -1 --oneline
..\venv\Scripts\pio run -e m5stack-core
..\venv\Scripts\pio device list
..\venv\Scripts\pio run -e m5stack-core -t upload --upload-port COM3
```

`git status` non deve mostrare nulla: se elenca file, fermati. Metti la tua porta al posto di `COM3`.

- [ ] Commit provato: `________`, uguale alla testa della PR
- [ ] Compilazione `SUCCESS`; caricamento con hash verificato

## 2. Ricerca con il BMS occupato

1. Collega l'**app** al BMS e lasciala collegata.
2. Avvia il monitor, poi premi una volta il tasto rosso del M5Stack:

   ```powershell
   cd C:\vanlibre
   .\venv\Scripts\pio device monitor -p COM3 -b 115200 -f default -f log2file
   ```

- [ ] La riga `AVVIO` dice **M1b**
- [ ] Il display alterna CERCO IL BMS e RIPROVO con il conto alla rovescia: 2, 4, 8, poi 15 secondi

Se SCBB si collega lo stesso, annotalo e continua. Poi chiudi l'app e spegni il Bluetooth del telefono.

- [ ] Entro un minuto: BMS TROVATO, MI COLLEGO, ATTENDO DATI, CONNESSO (alcuni passano in fretta)

## 3. Schermate, avvisi e luminosità

- [ ] Pulsante A: BATTERIA, con SOC, Ah, V, A, W, temperatura
- [ ] Pulsante C: CELLE, quattro tensioni, MIN, MAX e delta
- [ ] L'età del dato resta di pochi secondi
- [ ] Pulsante B (LUCE): giorno, sera, notte, poi di nuovo giorno; pagina e dati non cambiano
- [ ] La luminosità notturna si legge al buio e non abbaglia

**Con tutto regolare la fascia sopra i pulsanti è vuota:** è il risultato atteso. Protezioni e MOS si vedono sul display solo se c'è
un'anomalia; lo stato normale si legge nel log.

- [ ] Nel log: `MOS carica on, MOS scarica on, protezioni 0x0000`
- [ ] Sul display nessun avviso. Se ne appare uno, fotografalo e confrontalo con l'app, senza intervenire sul BMS

## 4. Disconnessione e ricollegamento

Si fa **solo con la distanza**. Porta con te M5Stack e portatile collegati, così il log continua.

1. Da CONNESSO, allontanati dal camper finché il collegamento cade. Il metallo aiuta; possono servire decine di metri.
2. Resta lontano almeno un minuto, premi A, B e C.
3. Torna vicino alla batteria e aspetta fino a un minuto, senza riavviare nulla.

- [ ] Compare DISCONNESSO per circa 1,5 secondi, poi RIPROVO e CERCO IL BMS
- [ ] I valori restano visibili ma **grigi** e l'età cresce
- [ ] I pulsanti rispondono anche da lontano
- [ ] Al ritorno si ricollega da solo; i valori tornano a colori e aggiornati
- [ ] DATI VECCHI: visto / non visto

**DATI VECCHI può non comparire:** serve un collegamento ancora attivo ma muto da oltre 5 secondi, mentre allontanandosi di solito il
Bluetooth cade prima. Se non lo vedi scrivi "non osservato": non è un errore.

## 5. Confronto con l'app

Il BMS accetta un collegamento alla volta. Con consumi stabili annota i valori di SCBB, scollega il cavo USB e premi due volte
in fretta il tasto rosso: il M5Stack si spegne. Poi apri l'app e confronta subito.

| Valore | SCBB | App |
|---|---|---|
| SOC (%) | | |
| Ah residui / totali | | |
| Tensione (V) | | |
| Corrente (A) e segno | | |
| Temperatura (°C) | | |
| Celle 1-4 (V) | | |
| Protezioni attive | | |
| MOS carica / scarica (solo lettura) | | |

## 6. Corrente negativa, facoltativa

Solo con un utilizzatore **già installato e usato normalmente**, per esempio luci o frigo a 12 V. Niente collegamenti improvvisati.

1. Spegni il caricatore; di giorno anche il pannello può coprire il consumo.
2. A riposo annota la corrente, poi accendi il carico per un paio di minuti.

- [ ] Stato SCARICA, corrente e potenza **negative**: `____ A`, `____ W`
- [ ] Nell'app, con lo stesso carico, stesso segno e valore simile
- [ ] Spento il carico, la corrente torna al valore iniziale

Se resta positiva, qualcosa sta ancora caricando: la prova non è valida, non è un errore di SCBB.

## 7. Durata e log

- [ ] Se possibile un'ora acceso: righe `VITA` continue, nessun nuovo gruppo `AVVIO`, memoria minima stabile

Il log è in `C:\vanlibre\logs`. L'originale resta privato. Su una copia togli le righe `SCAN`, maschera la coda del BMS nelle righe
`BMS TROVATO` (`..xx:xx`) e rileggi tutto.

**Superata** se passano i punti da 1 a 5 senza riavvii. Punti 6 e 7 e DATI VECCHI: se mancano, restano dichiarati "non provati".

## Tornare a M1

```powershell
$env:PLATFORMIO_CORE_DIR = "C:\vanlibre\pio"
cd C:\vanlibre\scbb
git switch feature/m1-bms-display
..\venv\Scripts\pio run -e m5stack-core -t upload --upload-port COM3
```
