# Prova di M1 dal Mac

Guida per compilare M1, caricarla sul M5Stack Core Basic e provarla con il BMS reale.

**Finora:** M1 è stata provata da Windows su un M5Stack Core Basic e un BMS reale: [esito](m1-hardware-results.md),
[guida Windows](m1-hardware-test-windows.md). Su macOS
la compilazione è riuscita in CI sul commit `045979b`; la prova con la scheda dal Mac non è stata fatta.

Servono: Mac, M5Stack Core Basic, cavo USB **dati** (alcuni cavi portano solo corrente), batteria servizi accesa.
La prima volta PlatformIO scarica diverse centinaia di MB: conviene farlo a casa, prima di andare al camper.

## 1. Preparazione, una volta sola

Apri Terminale.

```sh
xcode-select --install      # installa git e python3; se ci sono già, lo dice e basta
python3 -m venv ~/scbb-venv
source ~/scbb-venv/bin/activate
pip install platformio==6.1.19
```

A ogni nuova finestra del Terminale ripeti `source ~/scbb-venv/bin/activate`.

Se PlatformIO segnala "Bad CPU type in executable" su un Mac con chip Apple, il compilatore ESP32 richiede Rosetta:
`softwareupdate --install-rosetta`.

## 2. Codice e compilazione

```sh
cd ~
git clone https://github.com/emanuele-tarchi-it/smart-camper-black-box.git
cd smart-camper-black-box
git checkout feature/m1-bms-display
pio test -e native
pio run -e m5stack-core
```

Atteso: test tutti `PASSED`, poi `SUCCESS`. Se hai già clonato il repository: `git pull` al posto del clone.

## 3. Porta seriale

Collega il M5Stack e lancia:

```sh
pio device list
```

Cerca una voce `/dev/cu.` che compare solo a M5Stack collegato, per esempio `/dev/cu.usbserial-…`,
`/dev/cu.SLAB_USBtoUART` o `/dev/cu.wchusbserial…`. Nei comandi sotto metti la tua al posto di `PORTA`.

Se non compare, vedi "Porta seriale assente" nella tabella dei sintomi.

## 4. Backup del firmware attuale (facoltativo)

Prima leggi quanta flash c'è:

```sh
pio pkg exec -p tool-esptoolpy -- esptool.py --port PORTA flash_id
```

Se `Detected flash size` è 16MB:

```sh
pio pkg exec -p tool-esptoolpy -- esptool.py --port PORTA --baud 460800 read_flash 0 0x1000000 ~/m5stack-backup.bin
```

Se è 4MB usa `0x400000` al posto di `0x1000000`. Per ripristinarlo:

```sh
pio pkg exec -p tool-esptoolpy -- esptool.py --port PORTA write_flash 0 ~/m5stack-backup.bin
```

Il backup può contenere le password Wi-Fi salvate dal vecchio firmware: tienilo per te.

## 5. Caricamento

Chiudi eventuali monitor seriali aperti, poi:

```sh
pio run -e m5stack-core -t upload --upload-port PORTA
```

Atteso: scrittura fino al 100%, `Hash of data verified`, `SUCCESS`. Il M5Stack si riavvia e mostra "CERCO IL BMS".

## 6. Log e prova con il BMS

1. **Chiudi del tutto l'app del BMS e spegni il Bluetooth del telefono.** Il BMS accetta una sola connessione.
2. Porta il M5Stack vicino alla batteria.
3. Avvia il log, salvandolo fuori dal repository:

   ```sh
   pio device monitor --port PORTA --baud 115200 | tee ~/scbb-m1.log
   ```

   Si esce con `Ctrl+C`. L'apertura del monitor può riavviare il M5Stack: è normale.
4. Aspetta "CONNESSO" e scrivi i valori mostrati.
5. Ferma il log, scollega il M5Stack, apri l'app e confronta.

| Valore | SCBB | App |
|---|---|---|
| SOC (%) | | |
| Ah residui / totali | | |
| Tensione (V) | | |
| Corrente (A) e segno | | |
| Temperatura (°C) | | |
| Celle 1-4 (V) | | |

Poi, nell'ordine:

- [ ] Carico acceso (luci, frigo): corrente **negativa**, stato SCARICA.
- [ ] Caricatore o pannello attivo: corrente **positiva**, stato CARICA.
- [ ] Pulsante C apre CELLE, pulsante A torna a BATTERIA.
- [ ] Allontanati fino a perdere il BMS: i valori diventano grigi, l'età del dato cresce, i pulsanti rispondono ancora.
- [ ] Torna vicino: si ricollega da solo.
- [ ] Un'ora acceso: nessun riavvio (nel log, righe `VITA` continue e un solo gruppo `AVVIO`).

## Cosa aspettarsi nel log

```text
[    0.52] AVVIO Smart Camper Black Box M1, ...
[    1.10] STATO CERCO IL BMS
[    5.20] SCAN  ..ee:ff   -60 dBm  DP04S007L4S200A  <- nome cercato
[    7.00] RETE  FF01 presente, notifiche si; FF02 presente, ...
[    7.30] RAW   frammento 20 byte: DD 03 00 ...
[    7.40] STATO CONNESSO
```

Esempio inventato: tempi, potenza del segnale e indirizzo saranno diversi.

Il log è diradato di proposito: dopo le prime righe, `DATI` compare ogni 30 secondi, `CELLE` e `frammento` ogni 60. Le letture
continuano ogni 1,5 secondi. Un `frammento` isolato non è un errore: gli altri sono arrivati ma non sono stati scritti.

Il log contiene nome del BMS, coda del suo indirizzo, frame grezzi e valori della batteria. I dispositivi estranei
appaiono come "(altro dispositivo)", senza nome né indirizzo intero.

## Sintomi

| Sintomo | Causa probabile | Cosa controllare |
|---|---|---|
| **Porta seriale assente** | Cavo di sola ricarica, driver mancante, M5Stack spento | Cambia cavo e porta USB, evita gli hub. Premi il tasto rosso. Il chip USB è un CP2104 o un CH9102: installa i driver dalla [pagina M5Stack](https://docs.m5stack.com/en/core/basic) e, se macOS lo chiede, autorizzali in Impostazioni → Privacy e sicurezza. Alcune revisioni non accettano cavi da USB-C a USB-C: prova da USB-A a USB-C |
| **Upload fallito**: `port is busy` | Porta occupata | Chiudi il monitor seriale e altri programmi che la usano |
| **Upload fallito**: `Failed to connect`, errori a metà | Cavo, velocità troppo alta, moduli impilati | Usa `pio run -e m5stack-core-slow -t upload --upload-port PORTA`. Stacca i moduli impilati, compreso il GPS |
| **Schermo nero** | Firmware che non parte, scheda riconosciuta male, retroilluminazione | Premi una volta il tasto rosso. Leggi il log: se le righe `AVVIO` ci sono, il firmware gira; "scheda M5 n." deve essere 1. Se si ripetono di continuo, si riavvia: guarda "motivo dell'ultimo riavvio" (9 = alimentazione insufficiente) |
| **BMS non trovato** | App del telefono collegata, distanza, nome diverso | Spegni il Bluetooth del telefono e aspetta un minuto. Avvicinati. Se nel log c'è "annuncia FF00, altro nome", il nome in `include/Config.h` va corretto. Se non compare nulla, vedi sotto "Il BMS non compare" |
| **BMS trovato ma nessuna risposta** | Modulo che chiede una password, caratteristiche diverse, frame inattesi | Nella riga `RETE` controlla che FF01 e FF02 siano presenti. Se ci sono righe `RAW` o `ERR`, salvale: mostrano cosa risponde. Se non arriva nulla, l'app chiede una password? M1 non la gestisce |
| **Valori assurdi** | Formato diverso da quello documentato, batteria di un altro | Confronta con l'app nello stesso momento. In basso compare "OMONIMI"? Potrebbe essere un altro BMS. Conserva la riga `RAW` accanto alla riga `DATI` sbagliata |
| **Disconnessioni** | Distanza, ostacoli metallici, telefono che si ricollega | Avvicina il M5Stack. Tieni spento il Bluetooth del telefono. Nel log annota il codice della riga "disconnesso, codice" e ogni quanto succede |

### Il BMS non compare

Si possono mostrare per una volta i nomi di tutti i dispositivi vicini:

```sh
PLATFORMIO_BUILD_FLAGS="-DSCBB_LOG_ALL_NAMES=1" pio run -e m5stack-core -t upload --upload-port PORTA
```

Quel log conterrà nomi di dispositivi di altre persone: non pubblicarlo. Poi ricarica il firmware normale con il
comando del punto 5.

## Dopo la prova

Conserva `~/scbb-m1.log`, la tabella compilata e una foto del display. Prima di pubblicarli rileggili.
Anche se funziona tutto servono: i frame reali di altri BMS possono diventare nuovi test.
