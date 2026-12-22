# Modello dati comune VanLibre

Codice: `lib/vanlibre_model/PowerReading.h`. Una lettura ha la stessa forma qualunque sia la marca. **Proposta**: diventa definitiva
quando almeno JBD e Victron l'hanno usata con dati veri.

## Regole

1. **Sconosciuto non è zero.** Ogni valore dice da dove viene.
2. **Positivo = energia che entra in batteria**, per corrente e potenza. Stessa convenzione del driver JBD.
3. Numeri interi in mV, mA, mW, per mille: niente arrotondamenti nascosti.
4. I codici del produttore si conservano, anche quando li traduciamo.
5. L'età si misura con un orologio che non torna indietro.

## Qualità del singolo valore

| `Origin` | Significato | Esempio |
|---|---|---|
| `Measured` | misurato dal dispositivo | tensione |
| `Estimated` | stimato dal dispositivo | carica in percentuale, autonomia |
| `Calculated` | calcolato da noi da valori misurati | potenza = tensione × corrente |
| `Unknown` | non trasmesso o dichiarato assente | corrente dell'Orion-Tr Smart |

In `.scbb` diventano `measured`, `estimated`, `inferred`, `unknown`.

## Fiducia nella decodifica

| `Confidence` | Significato |
|---|---|
| `Provisional` | il produttore dichiara il formato non definitivo |
| `Documented` | formato documentato, non provato da noi |
| `VerifiedOnHardware` | confrontato con un dispositivo vero. **Oggi nessuno** |

## Età e stato

`InstantReadoutSource` segue un dispositivo nel tempo:

| Stato | Che cosa mostrare |
|---|---|
| `NoKey`, `Waiting` | niente valori |
| `Confirming` | niente valori: servono tre annunci diversi e coerenti |
| `WrongKey`, `SuspectKey` | "controlla la chiave" |
| `Fresh` | valori |
| `Stale` | valori con l'età, evidenziati come vecchi |

Una ritrasmissione dello stesso annuncio non ringiovanisce il dato.

## Corrispondenze

| VanLibre | JBD (PR n. 1) | SmartShunt, BMV | Orion-Tr Smart | MPPT | Blue Smart |
|---|---|---|---|---|---|
| `voltageMv` | sì | sì | uscita | sì | uscita 1 |
| `currentMa` | sì | sì | **no** | sì | uscita 1 |
| `powerMw` | calcolata | calcolata | **no** | calcolata | calcolata |
| `socPermille` | sì | sì | no | no | no |
| `consumedMah` | no: ha gli Ah residui | sì | no | no | no |
| `remainingMinutes` | no | sì | no | no | no |
| `temperatureDeciC` | più sensori | se configurata | no | no | sì |
| `inputVoltageMv` | no | no | sì | no | no |
| `stage`, `errorCode` | no | no | sì | sì | sì |
| `alarmBits` | protezioni proprie | sì | no | no | no |

Il driver JBD **non è stato modificato**: l'adattatore verso questo modello va scritto dopo M1. Celle e Ah residui restano nel
suo modello finché non si decide se allargare quello comune.

## Più dispositivi insieme

BMS e shunt misurano punti diversi e **non devono coincidere**. VanLibre mostrerà la fonte di ogni valore, senza medie. Quale
usare per la carica principale lo sceglie chi possiede l'impianto.
