# Logbook energia

**Stato: progetto. Nessun codice.** Dipende dalla prova del BMS reale e della microSD.

Il cruscotto dice com'è la batteria adesso. Il logbook racconta che cosa è successo: quanto è entrato, quanto è uscito, quanto
costa una notte, quanto resta.

## Che cosa può sapere, e che cosa no

Il BMS misura **la corrente netta della batteria**, non i singoli apparecchi.

- Se il solare dà 10 A e il frigo ne usa 8, il BMS vede +2 A. Quegli 8 A non compaiono da nessuna parte.
- "Consumo" quindi significa **energia uscita dalla batteria**. Va scritto così nell'interfaccia.
- La **sorgente** di carica (DC-DC, rete, solare) non è nei dati JBD. Di norma è `unknown`. Può essere indicata a mano, o
  letta da un modulo futuro. Una deduzione, per esempio "in viaggio, quindi DC-DC", va marcata `inferred`: mai come fatto.
- Correnti molto piccole possono essere lette come zero. Da misurare sul BMS reale: un frigo o un antifurto a riposo
  potrebbero sfuggire.
- Il SOC è una stima del BMS e può derivare finché la batteria non fa una carica completa.

## Modello dati

Tre livelli, dal grezzo al leggibile:

| Livello | Contenuto | Durata proposta |
|---|---|---|
| Campione | una riga per intervallo | 90 giorni, poi si riassume |
| Sessione | carica, scarica o riposo, da inizio a fine | sempre |
| Giorno | entrata, uscita, SOC minimo e massimo, copertura | sempre |

Campione, una riga JSON (valori inventati):

```json
{"t":1800000060,"type":"energy.sample","dt":60,"cov":100,"soc":87,"ah":278.4,"v":13.28,"a":-12.3,"wh_in":0,"wh_out":2.72,"tc":[21.5],"cell":[3321,3318,3330,3325]}
```

| Campo | Significato |
|---|---|
| `t` `dt` | fine e durata dell'intervallo, secondi |
| `cov` | percentuale dell'intervallo davvero osservata |
| `soc` `ah` `v` `a` | ultimo valore di carica residua; tensione e corrente medie |
| `wh_in` `wh_out` | energia entrata e uscita, tenute **separate** |
| `tc` `cell` | temperature e celle, in °C e mV |
| `prot` `cyc` | protezioni e cicli, scritti solo quando cambiano |

Sessione: inizio, fine, tipo, SOC iniziale e finale, Ah e Wh, potenza massima, temperatura minima e massima, sorgente con
provenienza (`manual`, `measured`, `inferred`, `unknown`), copertura.

## Come si misura

1. Il BMS viene già letto ogni 1,5 secondi. In memoria si somma tensione × corrente × tempo.
2. Entrata e uscita si sommano a parte: una media di zero può nascondere 50 Wh dentro e 50 fuori.
3. Su microSD finisce **una riga al minuto** in attività, ogni 5 minuti a riposo, e subito se cambia una protezione o inizia
   una sessione.
4. Ogni intervallo tra due letture vale al massimo 5 secondi. Oltre, è un **buco**.

**Spazio:** una riga come quella sopra è di circa 165 byte. Sono circa 240 KB al giorno e 87 MB l'anno a una riga al minuto,
circa 17 MB l'anno a una ogni 5 minuti.

### Buchi

Un buco non si riempie. Si registra, e abbassa la copertura. La carica residua prima e dopo dice comunque quanti Ah sono
passati nel frattempo: si scrive come `gap_ah`, separata dal misurato. Un riepilogo con copertura sotto il 90% lo dichiara.

### Orologio

Il Core Basic non mantiene l'ora da spento. Proposta:

- ogni accensione ha un numero progressivo e un contatore di secondi;
- quando arriva un'ora certa, dal GPS o dall'app, si scrive un'**àncora** che data anche le righe precedenti della stessa
  accensione;
- le accensioni senza àncora restano in ordine, con data "sconosciuta". Mai una data inventata.

### Interruzioni di corrente

Stesse garanzie del diario M3: sola aggiunta, controllo per riga, coda spezzata ignorata. Si perde al massimo l'intervallo in
corso.

## Calcoli

| Risultato | Regola | Quando tacere |
|---|---|---|
| Sessione | corrente oltre 0,5 A nello stesso verso per 2 minuti; finisce dopo 5 minuti sotto soglia | copertura sotto il 90%: "parziale" |
| Notte | dalle 22 alle 8 locali, configurabile | ora sconosciuta |
| Per sosta e viaggio | incrocio con il diario M3 | senza GPS o ora |
| Autonomia | Ah residui sopra la riserva ÷ uscita media delle ultime 24 ore, mostrata come **intervallo** | meno di 6 ore di dati, o batteria in carica |
| Efficienza | Wh usciti ÷ Wh entrati tra due momenti con lo stesso SOC, meglio se 100% | SOC diversi, buchi |
| Salute | capacità misurata in una scarica ampia, confrontata con la nominale | mai da una sola sessione parziale; mostrare l'andamento |

Soglie da tarare su dati reali. La riserva è una scelta di chi viaggia: proposta 20%.

## Due conseguenze pratiche

- **Il BMS resta occupato.** Accetta una sola connessione: con SCBB sempre collegato, l'app del telefono non entra. Serve un
  comando "libera il BMS per 10 minuti".
- **SCBB consuma.** Un registro continuo richiede il dispositivo sempre acceso. Quanto assorbe va **misurato** prima di
  promettere qualcosa, con display spento. Se fosse troppo, si può leggere a intervalli, accettando più buchi.

## Privacy

L'energia sembra innocua, ma racconta quando il camper è abitato e quando è vuoto. È quindi un dato **privato**: nessuna
condivisione automatica. Per un aiuto tecnico si esporta un estratto senza date assolute né posizioni.

## Grafici ed esportazione

I grafici stanno nell'app compagna: SOC, potenza, entrata e uscita per giorno, notti a confronto, buchi visibili. Sul M5Stack
restano pochi numeri: oggi, ultima notte, autonomia. Esportazione in CSV e JSONL, secondo [scbb-format.md](scbb-format.md).

## Test previsti

- Corrente costante, a gradini e alternata: Wh esatti, entrata e uscita separate.
- Buchi di ogni durata: energia mai inventata, copertura corretta.
- Riavvii, contatore che ricomincia, ora che arriva tardi o all'indietro.
- Cambio dell'ora legale durante una notte.
- File tagliato in ogni byte, come in M3.
- Un giorno di frame reali del camper, ripuliti, con i totali confrontati con l'app del BMS.
