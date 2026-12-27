# M3: esito della prova su hardware reale

**Attivazione, riavvio e scrittura cifrata provati il 27 dicembre 2026**, da Emanuele Tarchi, su **un** M5Stack Core Basic con Module GPS
e **una** microSD da 32 GB in FAT32. Prova da fermo, con un **diario di prova**.

> **Non usarlo ancora per viaggi veri.** Nessuna app, né per iPhone né per Android, legge questo formato.

## Prima prova: attivazione non riuscita

Firmware del commit `4f4e129`, microSD appena formattata. Prima dell'attivazione la pagina indicava che nulla veniva salvato. Spiegazioni,
scelta e QR hanno funzionato; poi, due volte, `NON ATTIVATO`. Sulla scheda c'era un file `.dia` di 23 byte con la prima riga corretta.

**Causa:** il file veniva scritto, ma la verifica lo dava per non salvato. SCBB confrontava la dimensione prima e dopo la scrittura; in
Arduino-ESP32 2.0.17 `size()` di un file appena creato
[restituisce memoria non inizializzata](https://github.com/espressif/arduino-esp32/blob/2.0.17/libraries/FS/src/vfs_api.cpp).

**Correzione**, commit `ce799e5`:

- la dimensione si legge prima di aprire il file in aggiunta;
- il file nuovo viene riletto prima di salvare le chiavi, e tolto se qualcosa fallisce;
- ogni passaggio ha un [numero sul display e nel log](m3-privacy.md#se-lattivazione-non-riesce);
- `test/test_sdcard` riproduce il guasto con una libreria SD imitata.

## Seconda prova: superata

Firmware del commit `ce799e5`, codice di recupero nuovo.

| Prova | Risultato |
|---|---|
| Attivazione | `DIARIO ATTIVO` |
| Spegnimento e riaccensione | `DIARIO CIFRATO`, senza PIN né altre richieste |
| Rifornimento dal menu | registrato |
| File sulla microSD | 593 byte: intestazione e due righe cifrate, `E1;1` e `E1;2`. Nessun dato leggibile |

La dimensione corrisponde al formato: 23 byte di intestazione e due righe da 285.

## Non ancora provato

- **Riaprire le righe con il codice**, con `tools/diary_reference.py`. Finora si è visto che il file è illeggibile senza codice, non che
  quello scritto dal M5Stack si apra: questo lo dicono solo i test nativi.
- Partenze, soste e fine viaggio reali; guida, gallerie, garage. Non bloccano lo sviluppo.
- "Completa l'ultimo" dopo uno spegnimento.
- microSD tolta, rimessa, scambiata o piena; corrente tolta durante un salvataggio.
- Tempi di scrittura, memoria libera e uso prolungato.
- Altre schede microSD e l'alimentazione definitiva nel camper.

Nessun esperto di sicurezza ha esaminato la cifratura. Per privacy non sono pubblicati codice, nome e contenuto del file, posizione e log.
