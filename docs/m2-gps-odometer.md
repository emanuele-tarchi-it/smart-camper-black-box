# M2: GPS, distanza e odometro stimato

**Stato: la prima versione è stata [provata da fermo](m2-hardware-results.md)** su un M5Stack Core Basic, un BMS JBD e un Module GPS
NEO-M8N, e lasciata ferma una notte contava metri inesistenti. La correzione descritta qui è coperta da test nativi e simulazione, con
rumore inventato, e ha superato
[una notte intera da fermo](m2-hardware-results.md#notte-intera-con-la-correzione). **La marcia non è ancora stata provata.**

![](img/m2-gps.png) ![](img/m2-odometro.png) ![](img/m2-ora.png)

Immagini disegnate su PC con dati inventati.

## Collegamento

Il modulo di Emanuele è un **M5Stack Module GPS con NEO-M8N** e ponticelli di fabbrica: trasmette su GPIO 16. È l'unico provato;
per gli altri in tabella vale solo la documentazione M5Stack.

Il GPS è attivo **solo se si indica il pin**, per esempio con l'ambiente `m5stack-core-gps`. L'ambiente normale `m5stack-core` resta
senza GPS e la pagina mostra "GPS SPENTO". SCBB riceve soltanto: non invia nulla al modulo.

| Modulo | Pin su cui riceve il Core Basic | Baud | Fonte |
|---|---|---|---|
| Module GPS (M003, NEO-M8N) | GPIO 16 | 9600 | [M5Stack](https://docs.m5stack.com/en/module/Module_GPS) |
| Module COMX GPS (NEO-M8N) | a scelta con i DIP: 16, 5 o 15 | 9600 | [M5Stack](https://docs.m5stack.com/en/module/comx_gps) |
| Module GNSS (M135, NEO-M9N) | a scelta con i DIP | 38400 | [M5Stack](https://docs.m5stack.com/en/guide/module_gnss/pins_change) |
| Unit GPS (U032, AT6558) su Porta C | GPIO 16 | 9600 | [M5Stack](https://docs.m5stack.com/en/unit/gps) |

Il Core Basic da solo ha la Porta A, che è I2C. Per la Unit GPS serve una base con la Porta C.
La velocità viene trovata da sola tra 9600 e 38400.

Da controllare prima di accendere, con qualsiasi modulo:

- [ ] Sigla del modulo, sul retro o sulla confezione.
- [ ] Posizione dei DIP, se ci sono.
- [ ] Il pin scelto non è usato dal M5Stack: evita 4, 14, 18, 19, 23, 27, 32, 33 (display e microSD), 37-39 (pulsanti), 1 e 3
      (USB), 21 e 22 (I2C). 5, 15 e 0 influiscono sull'avvio dell'ESP32: meglio 16.
- [ ] Antenna collegata e con vista del cielo. Il primo fix può richiedere diversi minuti.

Se il modulo trasmette su GPIO 16:

```sh
pio run -e m5stack-core-gps -t upload --upload-port PORTA
```

Per un altro pin, cambia `SCBB_GPS_RX_PIN` in `platformio.ini`.

## Uso

A e C scorrono le pagine: BATTERIA, CELLE, GPS. Sui pulsanti c'è scritto dove portano. B è LUCE sulla batteria e sulle
celle, ODO sulla pagina GPS.

**ODO** serve a copiare il contachilometri del cruscotto: A aumenta la cifra, C passa alla successiva, B conferma. Non si
apre sopra i 5 km/h e si chiude da solo se ci si muove o dopo 30 secondi senza premere.

## Ora italiana

Il GPS fornisce data e ora UTC. Il display mostra l'**ora italiana**, con scritto `solare` o `legale`. Non serve internet.

[Provata su hardware](m2-hardware-results.md#ora-italiana) il 27 dicembre 2026, con l'ora solare. L'ora legale è coperta solo da test nativi.

| Periodo | Ora |
|---|---|
| Solare | UTC+1 |
| Legale, dall'ultima domenica di marzo all'ultima di ottobre | UTC+2 |

Il cambio avviene alle **01:00 UTC**: a marzo le 02:00 diventano le 03:00, a ottobre le 03:00 tornano le 02:00. Il M5Stack calcola da sé le
due domeniche di ogni anno.

**Ora legale automatica** è attiva all'inizio. Per cambiarla: pagina GPS, da fermi, tieni premuto B per un secondo, poi A per cambiare e B
per uscire. Disattivata, resta sempre UTC+1. La scelta si conserva a camper spento. Con una pressione breve, B apre ODO al rilascio.

**Resta in UTC** tutto ciò che non è sul display: l'ora ricevuta dal GPS, i calcoli interni e, quando ci sarà, il diario. Così un cambio
d'ora non crea buchi o doppioni. Il log seriale non contiene ore, solo i secondi dall'accensione.

Limiti:

- La regola è quella europea in vigore ([direttiva 2000/84/CE](https://eur-lex.europa.eu/eli/dir/2000/84/oj)). Se la legge cambia serve un
  firmware nuovo. Disattivando l'impostazione si ottiene solo l'ora solare fissa, **non** un'eventuale ora legale permanente.
- L'ora resta quella italiana anche all'estero: è sbagliata, per esempio, in Portogallo, nel Regno Unito e in Grecia.
- Senza GPS non c'è un orologio: finché non arriva l'ora, il display mostra `--:--`. Se il segnale si perde, l'ultima ora diventa grigia.

## Fermo o in viaggio

Un GPS fermo non sta mai fermo: la posizione scivola di decine di metri. Il 26 dicembre 2026, dopo una notte, la prima versione aveva
contato circa **800 m** con il dispositivo sulla finestra. Dettagli: [prova reale](m2-hardware-results.md#notte-alla-finestra).

Ora la distanza dipende da uno stato, in `lib/gnss/MotionTracker`. Il [diario di M3](m3-trip-diary.md#viaggi-e-soste) usa lo stesso stato, così
odometro e diario non possono contraddirsi.

```text
        3 s oltre 5 km/h
 FERMO -----------------> POSSIBILE PARTENZA
   ^ ^                       |          |
   | +-- non confermata -----+          | velocita' E spostamento
   |     metri scartati                 | metri accreditati
   |                                    v
   | 5 min             10 s < 3 km/h
 POSSIBILE SOSTA <----------------- IN VIAGGIO
        +--- 3 s oltre 5 km/h e 15 m --->
```

| Stato | Metri |
|---|---|
| FERMO | mai |
| POSSIBILE PARTENZA | contati a parte: accreditati alla conferma, altrimenti scartati |
| IN VIAGGIO | un tratto ogni 10 metri, sopra 3 km/h |
| POSSIBILE SOSTA (semaforo, coda) | mai; ripartendo si contano dall'inizio del movimento |

### Conferma della partenza

Basta una riga. I secondi si sommano, anche se in mezzo ci si ferma. Lo spostamento è in linea retta, da dove è iniziato il movimento.

| Partenza | Velocità | Per | Spostamento | Segnale |
|---|---|---|---|---|
| normale | 10 km/h | 10 s | 100 m | buono: 6 satelliti, HDOP fino a 3 |
| strada lenta | 5 km/h | 60 s | 300 m | buono |
| segnale mediocre | 20 km/h | 30 s | 300 m | utilizzabile: 5 satelliti, HDOP fino a 4 |

Si rinuncia dopo 2 minuti sotto i 5 km/h, o 10 minuti in tutto. All'inizio del viaggio "Da acceso" resta quindi fermo per i primi 100
metri o più, poi li aggiunge tutti insieme.

### Errori del GPS

| Situazione | Comportamento |
|---|---|
| Punto non utilizzabile | ignorato: lo stato resta quello |
| Picco di velocità | da fermi non aggiunge nulla. Un aumento oltre 4 m/s² non vale come movimento |
| Salto di posizione | si misura dall'**ultimo punto valido**: distanza possibile alla velocità indicata, più metà, più 30 m |
| Salto che insiste per 5 punti | si riparte da lì, senza aggiungere nulla: un "tratto perso" |
| Galleria | linea retta **solo se** IN VIAGGIO, sopra 15 km/h all'ingresso, fino a 15 minuti, media tra 5 e 130 km/h |
| Segnale perso e ritrovato nello stesso posto | nessun metro. Dopo 5 minuti è una sosta, dall'ora in cui ci si era fermati |

Soglie in `lib/gnss/MotionTracker.cpp`. Sono scelte ragionate, **non tarate su strada**.

### Che cosa si perde

- Manovre e spostamenti sotto i 100 m, o sotto i 300 m se mai oltre i 10 km/h.
- Una coda a 3-5 km/h dopo essersi fermati: i metri non contano e dopo 5 minuti risulta una sosta.
- Con 5 satelliti o HDOP tra 3 e 4, i viaggi che non superano i 20 km/h; con meno, tutti.
- La strada prima del primo fix, le curve in galleria, le gallerie prese da quasi fermi.
- Se si toglie corrente durante una possibile partenza, solo i metri provvisori.

La correzione manuale serve anche a questo.

### Contatori per la prova

La riga in basso della pagina GPS alterna ogni 3 secondi la posizione, lo stato e questi contatori, dall'accensione:

| Riga | Significato |
|---|---|
| `Evitati: picchi` | metri che la prima versione avrebbe contato da fermi per un picco di velocità. Comprende le piccole manovre vere |
| `Evitati: segnale` | come sopra, per un segnale debole scambiato per galleria |
| `Picchi`, `deriva` | picchi oltre 3 km/h da fermi; distanza massima dal punto medio |
| `Debole`, `partenze` | minuti senza un punto utilizzabile; partenze confermate |

Il log seriale ne riporta qualcuno in più, ogni 30 secondi. Aprire la seriale può riavviare il M5Stack e azzerare tutto: **la mattina leggi
prima il display.** Nessun contatore contiene posizione, orari o odometro, ma la pagina li mostra accanto: **non pubblicarne la foto intera.**

## Come funziona l'odometro

Totale = ultimo valore inserito + metri GPS × fattore.

A ogni correzione il fattore si avvicina al rapporto tra chilometri del cruscotto e chilometri GPS, pesato sui
chilometri: un tratto lungo conta di più. Non impara se:

- sono passati meno di 50 km dall'ultimo valore, perché il cruscotto mostra chilometri interi;
- lo scarto supera il 10%, probabile errore di battitura. Il valore inserito viene comunque accettato.

Il fattore insegue il **cruscotto**, che può sbagliare a sua volta: SCBB resterà allineato a quello, non alla distanza vera.

Il valore è salvato nella memoria interna ogni chilometro, e dopo un minuto di sosta. Togliendo corrente in marcia si
perde al massimo circa un chilometro.

## Privacy

La posizione resta sul display. Non viene salvata in questa milestone e non compare mai nel log seriale.

## Verifiche su hardware

Dettagli e limiti: [esito della prova da fermo](m2-hardware-results.md).

- [x] La pagina GPS passa da CERCO SATELLITI a GPS OK.
- [x] Da fermo per poco tempo: "Da acceso" resta a 0,0 km. Prima versione.
- [ ] Velocità vicina a quella del tachimetro, che di solito segna un po' di più.
- [x] Prova iniziale alla finestra, con la correzione: "Da acceso" 0,0 km.
- [x] Una notte intera alla finestra, con la correzione: "Da acceso" 0,0 km e 0 partenze.
- [ ] Una notte nel camper.
- [ ] Una manovra nel piazzale: nessuna partenza.
- [ ] Semafori e una sosta di 10 minuti: lo stato torna FERMO solo nella sosta.
- [ ] Un tragitto noto di almeno 20 km: confronto con il cruscotto.
- [ ] Una galleria e un garage.
- [x] Ora uguale a quella del telefono, con scritto `solare` in inverno.
- [x] Ora legale automatica: tenere premuto B, cambiare, spegnere e riaccendere: la scelta resta. In inverno l'ora non cambia.
- [ ] Il cambio vero di fine marzo.
- [x] Spegnere e riaccendere: l'odometro inserito a mano viene conservato.
