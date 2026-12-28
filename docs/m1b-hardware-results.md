# M1b: esito della prova su hardware reale

**M1b superata il 25 dicembre 2026, nella parte provata**, su un M5Stack Core Basic e un BMS JBD reale.
Prova eseguita da Emanuele Tarchi sul suo Pilote R380, seguendo la [checklist](m1b-hardware-test.md).

Vale per **questa** scheda e **questo** BMS. Gli avvisi di protezione e MOS **non sono stati osservati**: vedi sotto.

| | |
|---|---|
| Firmware | branch `feature/m1b-bms-robustness`, commit `29676ab` |
| Computer | Windows, porta `COM3` in quella prova |
| Compilazione | riuscita: RAM statica 12,6%, flash 26,6% |
| Caricamento | riuscito, hash verificato |
| App di confronto | Overkill |

## Provato

| Prova | Risultato |
|---|---|
| Ricerca con BMS occupato dall'app | CERCO IL BMS e RIPROVO; nel log "BMS non trovato" e attese di 2, 4, 8 e poi 15 secondi |
| Collegamento automatico | chiusa l'app, senza riavviare: BMS TROVATO, MI COLLEGO, ATTENDO DATI, CONNESSO |
| Schermata Batteria (A) | 100%, 320,7 / 320,8 Ah, 14,04 V, 0,00 A, FERMO, 0 W, 7,2 °C |
| Schermata Celle (C) | 3,507 / 3,518 / 3,513 / 3,511 V, delta 11 mV, MIN e MAX visibili |
| Pulsante B | la luminosità cambia |
| Condizioni normali | MOS di carica e scarica attivi, protezioni `0x0000`, fascia avvisi vuota |
| **Corrente in scarica**, lampadina a filamento | SCARICA, **-1,8 A**, **-26 W**, 13,99 V, 100%, 320,7 / 321 Ah, 7,3 °C |
| **Perdita del collegamento**, allontanandosi | stato disconnesso, DATI VECCHI e RIPROVO; valori grigi, età crescente, fotografata a 25 s (Batteria) e 35 s (Celle) |
| Pulsanti durante la disconnessione | A, B e C funzionanti |
| **Ricollegamento automatico**, tornando vicino | CONNESSO senza riavvio, dato di 0-2 secondi |

Durante la disconnessione il Core Basic era alimentato dalla sua batteria interna: quella parte è documentata da osservazione e foto
del display.

## Confronto con l'app

Batteria a riposo, luce spenta. Overkill è stata aperta subito dopo aver spento il Core Basic.

| Valore | SCBB | Overkill |
|---|---|---|
| SOC | 100% | 100% |
| Capacità | 320,6 / 321 Ah | 320,6 / 320,8 Ah |
| Tensione | 13,99 V | 13,99 V |
| Potenza | 0 W | 0,0 W |
| Temperatura | 7,3 °C | 7,3 °C |

I valori coincidono; il display arrotonda la capacità totale. Overkill mostrava anche MOS di carica e scarica attivi e nessun allarme.

Le celle nell'app erano 3,494 / 3,504 / 3,499 / 3,498 V, delta 10 mV: poco più basse della lettura SCBB **precedente**, per
l'assestamento dopo la carica completa. Non sono letture dello stesso momento.

Il confronto è stato fatto a riposo: il valore in scarica non è stato confrontato con l'app.

## Non osservato

- **Fascia di avviso con una protezione attiva o un MOS disattivato.** Non è stata provocata, di proposito. È verificata solo nei test
  nativi; sull'hardware si sa soltanto che resta vuota quando tutto è regolare.

## Non provato

- Uso prolungato di un'ora.
- Alimentazione definitiva in camper e funzionamento in marcia.
- BMS che chiedono una password Bluetooth.
- Due BMS con lo stesso nome.

Il log grezzo resta privato: contiene parti di indirizzi Bluetooth.
