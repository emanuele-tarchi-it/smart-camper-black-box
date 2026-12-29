# Contratto dati comune

> **Scritto il 22 dicembre 2026.** Da allora il diario del firmware è sempre cifrato e lo legge l'app M5. Le altre differenze vanno
> ricontrollate sul codice di oggi prima di usarle; la colonna Android si riferisce alla PR n. 9, non al nuovo companion.

Firmware, Android, Victron e `.scbb` descrivono le stesse cose in modi diversi. Alcune differenze sono sane, altre produrranno errori
silenziosi. Qui sono elencate dal codice delle PR; la soluzione è una **proposta [P]**, senza riscrivere tutto.

## Batteria

| Dato | Firmware (n. 1) | Android (n. 9) | Victron (n. 10) | `.scbb` (n. 8) | Problema |
|---|---|---|---|---|---|
| Tensione, corrente | interi mV, mA | decimali V, A | interi mV, mA | decimali V, A | conversioni da provare |
| Segno: + entra in batteria | sì | sì | sì, **da confermare** | sì | se Victron è opposto, tutto si inverte |
| Carica | percento | percento | per mille | percento | fattore 10 |
| Capacità | residua, in mAh | residua, in Ah | **consumata** | residua, `ah` | 🔴 significati diversi |
| Valore assente | flag o zero | `null` | `Unknown` | `null` | 🟡 nel firmware zero può voler dire "non so" |
| Provenienza | no | no | sì, per ogni valore | sì | persa in esportazione |
| Dato vecchio dopo | 5 s | 5 s | 10 s, provvisorio | non definito | 🟡 |
| Potenza | calcolata | calcolata | calcolata, dichiarata | non distinta | |
| Allarmi | 13 testi | 13 testi, altre parole | altri 14, altro significato | numero `prot` | 🔴 lo stesso numero vuol dire cose diverse per marca |
| Quale dispositivo | uno solo | uno solo | chi chiama lo sa | nessun campo | 🔴 con BMS e shunt insieme non si sa chi ha misurato |

## Diario

| Dato | Firmware (n. 6) | Android (n. 9) | `.scbb` (n. 8) | Problema |
|---|---|---|---|---|
| Identificativo | numero progressivo | 16 caratteri casuali | casuale | 🔴 due M5Stack avranno entrambi l'evento 1 |
| Ora sconosciuta | 0 | sempre presente | `null` | 🔴 0 diventerebbe il 1970 |
| Posizione | interi, gradi × 10⁷ | decimali | decimali | arrotondamento |
| Odometro | metri | km interi | km interi | si perdono i metri |
| Litri e costo | centilitri, centesimi | decimali, EUR | decimali, valuta | valuta implicita nel firmware |
| Fine sosta | riga `SE` con minuti | `stop.end` con ora e minuti | minuti nella riga `stop` | 🟡 `stop.end` manca nella specifica |
| Avvio viaggio | automatico | **a mano** | non definito | 🟡 stesso giro, viaggi diversi |
| Fine viaggio | dopo 4 ore | **a mano** | non definito | 🟡 |
| Correzione odometro | impara un fattore | nessun fattore | non definita | 🟡 chilometri diversi a parità di strada |
| Qualità del GPS | satelliti e HDOP | precisione in metri | | inevitabile, va dichiarata |
| Posizioni | cifrate, sempre | cifrate di norma | vault di norma | tre schemi di cifratura diversi |

## `.scbb`

| Punto | Specifica (n. 8) | Android (n. 9) | Problema |
|---|---|---|---|
| Versione | bozza 0.0 | scrive 0.1.0 | 🟡 l'app è più avanti della specifica |
| Classe di `diary.jsonl` | `private`, anche con posizioni nell'esempio | `sensitive` se contiene posizioni | 🔴 l'esempio contraddice la regola |
| Cifratura | chiave pubblica sul dispositivo | passphrase | 🟡 entrambe `age`, ma non intercambiabili |
| Chi scrive dal firmware | convertitore previsto | | 🔴 **non esiste**: oggi il diario dell'M5Stack non entra in `.scbb` |

🔴 può produrre dati sbagliati o esposti. 🟡 confonde o perde qualcosa.

## Proposta: un contratto, non una riscrittura [P]

Ogni parte tiene i propri tipi interni. Il contratto vale **solo dove i dati escono**: file, esportazione, scambio tra dispositivi.

1. **Sconosciuto è `null`**, mai 0. Vale soprattutto per l'ora.
2. **Positivo entra in batteria.**
3. Unità nei file: V, A, Ah, Wh, °C, km, litri, percento. Negli interni ognuno sceglie.
4. **Residuo e consumato sono campi diversi.** Uno non si ricava dall'altro senza dichiararlo.
5. Ogni valore può dire la provenienza: `measured`, `estimated`, `manual`, `inferred`, `unknown`.
6. Ogni misura dice **quale dispositivo**, con un nome scelto dalla persona. Mai indirizzo o numero di serie.
7. Allarmi: marca, codice originale e, se lo conosciamo, significato comune.
8. Identificativi casuali. Il convertitore li crea una volta e li ricorda.
9. Il file dichiara come sono nati i viaggi: automatici o a mano.
10. Chi legge conserva ciò che non riconosce.

Il modello di `PowerReading`, nella PR n. 10, è la base più completa per la batteria. Gli mancano Ah residui, celle e dispositivo.

## Test di conformità [P]

Una cartella di **casi condivisi**, tutti sintetici: dati in ingresso e risultato atteso, in JSON. Ogni parte scrive un piccolo adattatore e
li esegue nella propria CI. Nessuno importa il codice dell'altro.

| Caso | Controlla |
|---|---|
| frame JBD già pubblicati | firmware e Android leggono gli stessi numeri |
| corrente in carica e in scarica | segno |
| SOC 87,0% da JBD e da Victron | percento e per mille |
| corrente assente, come sull'Orion | resta `null`, potenza compresa |
| rifornimento senza ora | `null`, non 1970 |
| due diari con lo stesso numero di evento | restano distinti |
| sosta aperta, poi chiusa | stessa durata ovunque |
| stesso percorso inventato | distanze entro una tolleranza dichiarata |
| pieno, parziale, pieno | stesso consumo |
| diario con posizioni | mai in chiaro senza scelta esplicita |
| campo sconosciuto | conservato |

**Ordine proposto:** prima i casi, dopo M1c, partendo dai frame reali. Poi le correzioni che i casi rivelano. Il convertitore del diario
arriva con M5. **Non serve per la prova M1** e non deve ritardarla.
