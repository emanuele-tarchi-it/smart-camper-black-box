# M5Stack Core Basic

**Un esemplare è stato provato con SCBB**, a dicembre 2026: [M1](../m1-hardware-results.md), [M1b](../m1b-hardware-results.md),
[M2](../m2-hardware-results.md), [M3](../m3-hardware-results.md). I dati qui sotto vengono dalla
[documentazione M5Stack](https://docs.m5stack.com/en/core/basic) e dal codice.

| Voce | Valore |
|---|---|
| Processore | ESP32 classico, 520 KB di RAM interna |
| Display | 320×240 |
| Flash | 4 MB nelle prime versioni, 16 MB da giugno 2020 |
| Chip USB | CP2104 oppure CH9102: servono driver diversi |
| Ora a dispositivo spento | non mantenuta |

## Pin usati da SCBB

| GPIO | Uso | Da |
|---|---|---|
| 14, 18, 19, 23, 27, 32, 33 | display e bus SPI | M1 |
| 37, 38, 39 | pulsanti C, B, A | M1 |
| 1, 3 | porta USB seriale | M1 |
| 4 | microSD | M3 |
| 16 | ricezione GPS, solo se configurata | M2 |

Il GPS non usa alcun pin di trasmissione. GPIO 0, 5 e 15 influiscono sull'avvio: meglio evitarli.

## Limiti che contano

- **Memoria:** SCBB usa uno schema da 3 MB per il programma, adatto anche ai 4 MB. Non prevede aggiornamenti senza cavo.
- **Moduli:** più moduli impilati possono contendersi gli stessi pin.
- **Alimentazione:** in camper serve un convertitore da 12 V a 5 V stabile, protetto da fusibile.
- **Consumo:** mai misurato con SCBB. È il gate G3 della [roadmap](../../ROADMAP.md).

Per caricarlo dal Mac: [prova hardware di M1](../m1-hardware-test.md).
