# Registro energia

**Stato, 28 dicembre 2026: prima versione, coperta da test nativi con letture inventate. Soglie da tarare sul camper.**

SCBB annota quanta energia entra ed esce dalla batteria. Usa le letture del BMS che fa già per il display: **non gli chiede altro e non gli
scrive nulla**.

"Uscita" è l'energia uscita **dalla batteria**, non il consumo degli apparecchi: se il solare dà 10 A e il frigo ne usa 8, il BMS vede +2 A.

## Uso

Pagina `ENERGIA`, dopo CELLE: sessione in corso (`IN CARICA`, `IN SCARICA`, `A RIPOSO`) e totale dall'accensione, con entrata e uscita separate.
Sotto, se sta salvando.

**Salva solo con il diario attivo**, con le stesse chiavi: lo apre lo stesso codice. Prima dell'attivazione non scrive nulla. Il file è a parte:
il diario `.dia` non viene toccato. Il M5Stack non può rileggere nemmeno questo.

I file si leggono e si esportano con l'app, quando la versione che li apre sarà unita, oppure sul PC, **solo con diari di prova**:
`python tools/energy_log.py CARTELLA --out CARTELLA` scrive `energia.csv`, `sessioni.csv` ed `energia.json`, **non cifrati**.

## Regole

| Regola | Valore |
|---|---|
| Energia fra due letture | media delle due, tensione × corrente × tempo; ogni metà va dalla sua parte, entrata o uscita |
| Buco | più di 5 secondi fra due letture: **non si riempie**, abbassa il tempo osservato |
| Buco lungo | più di 5 minuti: chiude la sessione |
| Carica o scarica | oltre 0,5 A nello stesso verso per 2 minuti; la sessione comincia da quando si è vista |
| Fine | sotto 0,5 A per 5 minuti |
| Righe | ogni 5 minuti, ogni 30 a riposo, a ogni cambio di sessione, 10 secondi dopo un cambio di protezioni o MOS |

Se manca corrente si perde al massimo il tratto in corso. Una scrittura fallita si ritenta una volta, poi quel tratto è perso e il log lo dice.

## Limiti

- Un consumo sotto la soglia di lettura del BMS non si vede. Il SOC è una stima del BMS.
- La **sorgente** di carica (alternatore, rete, solare) non è nei dati del BMS: non viene dedotta.
- Il BMS accetta una sola connessione: con SCBB collegato l'app del telefono non entra, e viceversa è un buco.
- Circa 130 KB al giorno, 4 MB al mese. Chi ha solo la microSD vede quando il registro cresceva e di quanto, non i valori.
- Se in fondo al file non c'è nessuna riga valida, il registro si ferma e lo dice: `Non salvo: file rovinato`. Il file non viene toccato.

## Formato, versione 1

File `/scbb/<nome>-001.ene`; oltre 4 MB si passa a `-002` e così via, con i numeri di riga che continuano. Cifratura, chiavi e MAC sono quelli del
[diario](m3-privacy.md#formato-versione-1), con un altro prefisso: una riga di un tipo non vale mai per l'altro.

```text
SCBB-ENERGIA;1;<nome del diario>
W1;<numero>;<testo sigillato>;<MAC>
```

Testo: `W1;<numero>;<ora UTC della fine, 0 se ignota>;CA;campo=valore...`

| Campo | Valori |
|---|---|
| `b` | accensione: numero della prima riga scritta da allora |
| `u` | fine del tratto, secondi dall'accensione |
| `d` | durata, secondi davvero osservati |
| `z` | 0 riposo, 1 carica, 2 scarica; inizio della sessione, secondi dall'accensione |
| `s` | SOC %, carica residua mAh, alla fine |
| `v` | tensione media, mV |
| `w` | potenza minima e massima, mW; negativa = uscita |
| `e` `a` | entrata e uscita: mWh, mAh |
| `t` | temperatura minima e massima, decimi di °C. Manca se non letta |
| `c` | cella minima, massima e differenza massima, mV. Manca se non letta |
| `p` | protezioni viste (tutte, sommate), stato dei MOS, cicli |

- Tipi e campi sconosciuti si ignorano.
- **Sessione:** le righe con gli stessi `b` e `z`. I suoi totali sono la somma.
- **Ora:** se è 0, la data la riga più vicina della stessa accensione che ce l'ha. Se nessuna ce l'ha, resta ignota: mai inventata.

### Vettore di prova

Con il [codice pubblico](m3-privacy.md#vettore-di-prova) del diario:

```text
testo = W1;1;1800000300;CA;b=1;u=300;d=300,297;z=2,0;s=87,278400;v=13280;w=-250000,-90000;e=0,13600;a=0,1025;t=215,221;c=3318,3330,12;p=0,3,12
riga  = W1;1;cpl13H6X2Nr0vNc2fRq0PCFSMzpYj97VhUSzvbmWn2_4hmMjjlNd4Jcgic0YfAuSCduip8R1gu_aSqhxb1mQZcNQCmrXAUDbtPrhkRF5fiTWFtVvRJ1EZSPIIgzDhhD7kOUpYxdSi5l8UEdZ1DBepK5nTNobr3Lw4MBDdlRd_FPclJ78K_9touzKykYH41MJnzo5CowFa-X9UvNUuHA6CA3S9fmOmY-ERI_W0opmkYfqejh85DteQdpHokhmOsmtuZMuQVs9TueIOp8ZGODt63w67tj9jOHT6QGDVbtwwDDi9zbDTbbGwFs9k2zlNZHL0tOYs1gYOS4TLCHjx_8_nZH0oj18DEjORVmUeOMVocMOnYsig5Yb4-6n4SXrpsM2Vqq77bOXv0UsfW3wdEoDgA;7IJ_C2S4oUCQcSN0f0Hepp_n1jGoLAEkCpC1ial3fX4
```

## Prove

`test/test_energy`: energia a corrente costante, a gradini e alternata, buchi, riavvii, giro dell'orologio, file tagliato in ogni punto della coda, scrittura
fallita, passaggio al file successivo. `tools/energy_log.py --self-test`, scritto da questa pagina e non dal firmware, controlla il vettore.

## Da verificare sul M5Stack

- [ ] Dopo mezz'ora il log ha righe `ENERG tratto di … salvato`; diario e distributori si leggono come prima.
- [ ] Un carico noto, per esempio 100 W per un'ora: circa 100 Wh usciti, più le perdite dell'inverter.
- [ ] Una carica completa confrontata con l'app del BMS o con lo SmartShunt.
- [ ] Spegnimento a metà, poi il file si apre con lo strumento.
