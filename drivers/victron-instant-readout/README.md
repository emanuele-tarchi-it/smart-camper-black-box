# VanLibre: Victron Instant Readout

**Mai provato su un dispositivo Victron.** Prima bozza del 22 dicembre 2026.

Legge i valori che i dispositivi Victron con Bluetooth trasmettono da soli, senza collegarsi e senza modificare nulla. Serve a
chi ha già un impianto Victron: VanLibre si adatta all'impianto, non il contrario. Tutto resta locale, senza account.

Il decoder è un nucleo separato, usabile da solo. Dal 28 dicembre 2026 lo usa anche il firmware M5Stack, per SmartShunt e Orion-Tr Smart:
[victron.md](../../docs/victron.md). **Non** è nell'app Android.

VanLibre non è affiliato a Victron Energy. I nomi dei prodotti servono solo a dire con che cosa è compatibile.

## Che cosa legge

| Dispositivo | Valori | Formato secondo Victron | Provato da noi |
|---|---|---|---|
| **SmartShunt, BMV-712 e simili** | tensione, corrente, carica, Ah consumati, autonomia, allarmi, un ingresso ausiliario | definito | **no** |
| **Orion-Tr Smart** | tensione d'ingresso e d'uscita, stato, errore, motivo di spegnimento. **Nessuna corrente** | definito | **no** |
| MPPT con Bluetooth | tensione, corrente, potenza dei pannelli, energia di oggi, stato, errore, carichi | definito | **no** |
| Blue Smart IP22 e simili | tensione e corrente della prima uscita, temperatura, stato, errore | **provvisorio** nel documento del 2022 | **no** |

Non gestiti: Orion XS, inverter, VE.Bus, batterie Victron, BatteryProtect. L'Orion XS usa un tipo che non è nel documento di
cui disponiamo: ce n'è una descrizione solo in un post della community.

## Documenti

- [Come funziona, fonti e punti incerti](docs/instant-readout.md)
- [Modello dati comune VanLibre](docs/data-model.md)
- [Chiave: recupero, cambio, perdita, protezione](docs/key-security.md)
- [Prova sull'impianto di Emanuele](docs/hardware-test.md)
- [Prossimi passi](docs/next-steps.md)

## Provare il codice

```sh
cd drivers/victron-instant-readout
pio test -e native          # test, con controlli di memoria
make decode_advert          # strumento di prova, per Mac e Linux
./decode_advert             # chiede la chiave senza mostrarla, poi gli annunci
```

```text
lib/vanlibre_model/   valori comuni a tutte le marche
lib/victron_ble/      annuncio, AES-128, decodifica, stato nel tempo, scelta dell'apparecchio giusto. C++11, nessuna dipendenza
test/                 test e annunci sintetici
tools/                generatore degli annunci sintetici, strumento a riga di comando
```

## Che cosa è provato

| Controllo | Dimostra | Non dimostra |
|---|---|---|
| Esempi ufficiali FIPS-197 e NIST per AES | che la cifratura è corretta | |
| 12 annunci **sintetici**, creati da un programma separato e cifrati con OpenSSL | che due letture del documento Victron concordano | che i dispositivi lo rispettino |
| 200.000 pacchetti casuali, record troncati a ogni lunghezza | che dati rovinati non causano errori di memoria | |
| 10.000 chiavi copiate male, 60 annunci ciascuna | nessun valore falso mostrato | che non possa mai succedere |
| 4 annunci pubblicati dalla community, confrontati una volta a mano e **non** inclusi | accordo con un'altra implementazione | il comportamento del tuo impianto |

**Nessuna di queste prove è una prova su hardware.**

## Crediti

Ideazione, direzione, integrazione e prove hardware: **Emanuele Tarchi**. Codice e documenti scritti con assistenza AI (Claude).
Licenza GPL-3.0-or-later.
