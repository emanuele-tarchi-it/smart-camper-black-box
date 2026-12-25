# M2: GPS, distanza e odometro stimato

**Stato: coperta da test nativi con coordinate sintetiche e [provata da fermo il 25 dicembre 2026](m2-hardware-results.md)** su un
M5Stack Core Basic, un BMS JBD e un Module GPS NEO-M8N. **Non ancora provata in marcia.**

![](img/m2-gps.png) ![](img/m2-odometro.png)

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

## Come conta la distanza

| Situazione | Comportamento |
|---|---|
| Meno di 5 satelliti o HDOP oltre 4 | il punto non viene usato |
| Sotto 3 km/h | fermo: la distanza non cresce |
| In marcia | si aggiunge un tratto ogni 10 metri |
| Più di 150 km/h tra due punti | salto del GPS, scartato |
| Fix perso da 5 secondi a 15 minuti (galleria) | si aggiunge la linea retta tra uscita e ingresso |
| Fix perso più a lungo, o posizione tutta nuova | si riparte senza aggiungere nulla e si conta un "tratto perso" |

Soglie in `lib/gnss/TrackFilter.cpp`. Sono scelte ragionate, **non tarate su strada**.

Errori attesi: manovre sotto i 3 km/h non contate, gallerie in curva sottostimate, strada percorsa prima del primo fix
persa. La correzione manuale serve anche a questo.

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
- [x] Da fermo per poco tempo: "Da acceso" resta a 0,0 km.
- [ ] Velocità vicina a quella del tachimetro, che di solito segna un po' di più.
- [ ] Una notte da fermi: "Da acceso" non cresce.
- [ ] Un tragitto noto di almeno 20 km: confronto con il cruscotto.
- [ ] Una galleria.
- [x] Spegnere e riaccendere: l'odometro inserito a mano viene conservato.
