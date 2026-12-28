# M1: esito della prova su hardware reale

**M1 superata il 23 dicembre 2026** su un M5Stack Core Basic e un BMS JBD reale.
Prova eseguita da Emanuele Tarchi sul suo Pilote R380.

Vale per **questa** scheda e **questo** BMS. Non dimostra che funzioni con altri BMS JBD.

| | |
|---|---|
| Scheda | M5Stack Core Basic, chip USB CH9102 |
| BMS | JBD, 4 celle LiFePO4, capacità dichiarata 320,8 Ah |
| Firmware | branch `feature/m1-bms-display`; il commit in testa quel giorno era `045979b` |
| Computer | Windows, PlatformIO 6.1.19 ([guida](m1-hardware-test-windows.md)) |
| Compilazione | riuscita: RAM statica 12,6%, flash 26,5% |
| Caricamento | riuscito, hash verificato |

Le modifiche successive a `045979b` nella PR n. 1 riguardano solo test e documenti: il firmware M1 unito in `main` è lo stesso.
**Il firmware M1b è diverso e questa prova non lo copre.**

## Provato

| Prova | Risultato |
|---|---|
| Ricerca e collegamento | BMS trovato e collegato; primi dati circa 7 secondi dopo l'avvio |
| Schermata Batteria a riposo | 78%, 250,2 / 321 Ah, 13,35 V, 0,0 A, 0 W, FERMO, 8,3 °C, dato di 0 secondi prima |
| Schermata Celle | 3,337 / 3,338 / 3,338 / 3,340 V, differenza 3 mV |
| In carica, caricatore NOCO | CARICA, **+4,7 A**, +62 W, 13,37 V, 78%: segno positivo corretto |
| Confronto con l'app del BMS | stessi valori, confermato da Emanuele dopo aver liberato il Bluetooth |
| Frammenti BLE | MTU 23: risposta `0x03` arrivata in 20 + 20 + 1 byte e ricomposta; `0x04` in 15 byte |
| Stabilità | oltre 2 minuti e mezzo di log senza errori né disconnessioni; memoria libera minima 199.180 byte |

Il display arrotonda la capacità totale (321 Ah), il log no (320,8 Ah). Foto e log delle celle sono di momenti diversi:
1 mV di scarto è normale.

## Non provato, o non riportato

Elenco riferito alla prova del 23 dicembre. Scarica e ricollegamento sono stati poi provati con il firmware M1b:
[esito del 25 dicembre](m1b-hardware-results.md).

- **Corrente in scarica** e suo segno negativo: finora verificati solo nei test.
- Perdita del segnale, valori grigi e **ricollegamento automatico**.
- Funzionamento per un'ora o più.
- Protezioni attive: nel log valgono sempre `0x0000`.
- Presenza di due BMS con lo stesso nome; BMS che chiedono una password.
- Alimentazione definitiva in camper e funzionamento in marcia.
- Tutto ciò che non fa parte di M1: M1b, GPS, diario su microSD, Android, Victron, POI, LoRa.

## Frame reali

Usati nei test nativi (`test/test_jbd`). Non contengono indirizzi né numeri di serie.

```text
0x03  DD 03 00 22 05 37 00 00 61 BC 7D 50 00 01 33 16 00 00 00 00 00 00 D6 4E 03 04 01 0A FE 00 00 00 7D 50 61 BC 00 07 F9 49 77
      78%, 250,2 / 320,8 Ah, 13,35 V, 0 A, 8,3 °C, 4 celle, 1 ciclo, MOS di carica e scarica attivi, protezioni 0x0000

0x04  DD 04 00 08 0D 0A 0D 0B 0D 0A 0D 0C FF 99 77
      3338, 3339, 3338, 3340 mV, differenza 2 mV
```

Il log completo non è pubblicato: l'originale contiene parti di indirizzi Bluetooth di dispositivi vicini.

## Due osservazioni sul log

**1. Le righe `DATI` compaiono ogni 30 secondi circa. È il comportamento progettato.**
Il firmware interroga il BMS ogni 1,5 secondi (celle ogni 3) e aggiorna il display a ogni risposta. Nel log scrive le prime
3 letture, poi una ogni 30 secondi, per restare leggibile. Coincide con il dato di 0 secondi prima visto sul display.

**2. Due volte una riga `frammento` è seguita dal frame completo circa 3 secondi dopo. Non è un ritardo del BMS.**
Anche i frammenti sono diradati: i primi 4, poi uno ogni 60 secondi. Le due righe vicine appartengono a **letture diverse**,
e gli altri frammenti sono arrivati ma non sono stati scritti. Non può essere un frame completato in ritardo: a ogni nuova
richiesta, quindi almeno ogni 1,5 secondi circa, il firmware azzera i resti di quella precedente.

| Riga | Limite nel codice | Tempi nel log reale (s) |
|---|---|---|
| `RAW` e `DATI` | 3, poi ogni 30 s | 6,9 · 8,3 · 9,8 · 40,1 · 70,6 · 100,8 · 131,0 · 161,4 |
| `CELLE` | 2, poi ogni 60 s | 7,0 · 10,0 · 70,7 · 131,3 |
| `RAW frammento` | 4, poi ogni 60 s | 6,8 · 6,8 · 6,9 · 7,0 · 67,4 · 128,0 |

Nessuna correzione necessaria. Resta un limite del log: da solo non dimostra che **ogni** lettura intermedia sia riuscita.
Un errore di decodifica comparirebbe come `ERR`; una singola richiesta senza risposta, invece, viene ripetuta senza scriverlo.
