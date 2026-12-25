# M1b: robustezza del BMS

Parte da M1 e non cambia il protocollo: sempre e solo le letture `0x03` e `0x04`.

**Stato: coperta da test nativi e [provata il 25 dicembre 2026](m1b-hardware-results.md) su un M5Stack Core Basic e un BMS JBD reale.**

La fascia di avviso con una protezione o un MOS anomalo **non è stata osservata** su hardware. Restano non provati l'uso prolungato,
l'alimentazione definitiva, la marcia, i BMS con password e quelli omonimi.

## Cosa cambia

![](img/m1b-allarme.png) ![](img/m1b-dati-vecchi.png)

Immagini disegnate su PC con dati inventati.

| Aspetto | M1 | M1b |
|---|---|---|
| Protezioni del BMS | solo nel log | fascia rossa sopra i pulsanti, su ogni pagina |
| Carica o scarica disattivata nel BMS | solo nel log | fascia arancione |
| BMS omonimi | avviso piccolo | fascia arancione |
| Collegamento attivo ma muto | "CONNESSO", valori grigi | "DATI VECCHI", rosso |
| Perdita del collegamento | subito "RIPROVO" | "DISCONNESSO", poi "RIPROVO n s" |
| Pulsante B | nessuna funzione | LUCE |

Con più avvisi insieme ne appare uno ogni 2,5 secondi, con un contatore. Se i dati sono vecchi la fascia diventa grigia:
l'allarme potrebbe non essere più attuale.

Gli stati in alto sono: CERCO IL BMS, BMS TROVATO, MI COLLEGO, ATTENDO DATI, CONNESSO, DATI VECCHI, DISCONNESSO, RIPROVO.
L'età dell'ultimo dato resta sempre visibile a destra, da quando ne arriva uno.

## Pulsante B: LUCE

Ogni pressione passa da giorno a sera a notte e poi ricomincia. È stato scelto perché è utile di notte, non apre
schermate e non nasconde dati. Dopo un riavvio si riparte da "giorno".

## Riconnessione

La sequenza è in `lib/bordo_core/LinkMachine`, separata dal Bluetooth e quindi simulabile:

- attese crescenti di 2, 4, 8 e 15 secondi, poi sempre 15, senza mai smettere;
- l'attesa si azzera solo con un **dato valido**: una connessione che non risponde continua ad allungarla;
- dopo 10 secondi senza dati validi il collegamento viene chiuso e ripreso;
- tutto avviene in un task separato: display e pulsanti non aspettano.

## Cosa provano i test

`test/test_link` collega le parti vere (ritmo, ricomposizione, decodifica) a un BMS simulato, per 60 secondi simulati:
frammenti da 3 byte, una risposta su tre corrotta, una su tre troncata, celle mai ricevute, silenzio improvviso.
In nessun caso un valore corrotto arriva al display. I frame sono sintetici, costruiti campo per campo nel test.

## Verifiche sul BMS reale

Procedura passo per passo, da Windows: [prova hardware di M1b](m1b-hardware-test.md).

- [ ] Le protezioni compaiono davvero nei bit documentati. **Non provocarle apposta**: se capitano, confronta con l'app.
- [x] Con carica e scarica attive nell'app non appare alcun avviso "DISATTIVATA".
- [x] "DATI VECCHI" e "DISCONNESSO" quando ci si allontana, ripresa al ritorno.
- [x] Il pulsante B cambia la luminosità.
- [ ] La luminosità notturna è adatta al buio: non riportato nella prova.
- [ ] Un'ora di uso senza riavvii.

SCBB resta un visualizzatore: non è un allarme certificato e non sostituisce le protezioni del BMS.
