# M3: diario di viaggio e rifornimenti da completare

**Stato: coperta da test nativi. Su un M5Stack reale sono [provati](m3-hardware-results.md) attivazione, riavvio e un rifornimento di
prova. Partenze, soste e viaggi reali non sono ancora stati provati.**

**Finché non lo attivi, il diario non salva nulla.** Dopo è sempre cifrato e **il M5Stack non può rileggerlo**: si leggerà in un'app
[non ancora esistente](m3-privacy.md). Lì trovi anche attivazione, codice di recupero e limiti.

![](img/m3-diario.png) ![](img/m3-menu.png) ![](img/m3-litri.png)

Immagini disegnate su PC con dati inventati.

## Uso

La pagina DIARIO si raggiunge con A e C e dice se sta registrando. Il pulsante B apre il menu, solo da fermi. Dentro il menu A è SU, C è
GIÙ, B è OK.

| Voce | Cosa fa |
|---|---|
| Rifornimento adesso | Salva subito ora, posizione e odometro stimato. Un solo OK |
| Completa l'ultimo | Litri, costo, chilometri del cruscotto, pieno sì o no. Compare solo se serve |
| Distributori | Numero, data, fonte e licenza dell'elenco usato da [M4](m4-fuel-stations.md#nel-firmware) |
| Ho perso il codice | Inizia un diario nuovo con un codice nuovo; il vecchio file resta |
| Esci | Chiude senza salvare |

### Rifornimento da completare

Il M5Stack ricorda **soltanto il numero di riga** dell'ultimo rifornimento da completare, anche dopo uno spegnimento, e il pulsante che
porta alla pagina diventa `DIARIO 1`. Completarlo aggiunge una riga che cita quel numero: non serve rileggere nulla.

- Si completa solo l'**ultimo**. Un nuovo rifornimento prende il suo posto; quello prima resta nel diario e si completerà nell'app.
- Trasformare una sosta passata in rifornimento richiede lo storico: si farà nell'app.
- Quello che non si sa si lascia a zero, o si risponde "Non li so": il rifornimento resta in attesa. Il M5Stack non mostra ciò che era già
  stato inserito e propone di nuovo tutte le domande; zero significa "non cambiare". Smette di segnalarlo quando litri, costo, chilometri e pieno
  arrivano tutti nella stessa volta.
- I chilometri proposti sono quelli stimati di **adesso**, da correggere: l'odometro stimato non diventa mai "reale" da solo.
- Dopo 30 secondi senza premere, o se il camper si muove, il menu si chiude. Le risposte si salvano tutte insieme all'ultima domanda.

## Viaggi e soste

Il diario non ha regole proprie: usa lo **stesso stato dell'odometro**, descritto in
[Fermo o in viaggio](m2-gps-odometer.md#fermo-o-in-viaggio). Se l'odometro non conta metri, il diario non scrive partenze.

| Evento | Quando si scrive | Che cosa si annota |
|---|---|---|
| Partenza | alla conferma: velocità **e** spostamento sostenuti | ora, luogo e odometro dell'inizio, prima dei primi metri |
| Sosta | dopo 5 minuti da fermi | ora e luogo in cui ci si è fermati |
| Fine viaggio | dopo 4 ore di sosta, anche se nel frattempo si toglie corrente | vale l'inizio della sosta |

- Una possibile partenza scartata, un semaforo o una coda **non scrivono nulla**.
- Senza segnale non viene deciso nulla: una galleria non è una sosta. In un garage la sosta si scrive quando il segnale torna, con l'ora
  giusta. **Se si toglie corrente prima, quella sosta manca** e alla ripartenza il viaggio risulta continuato.
- Se si toglie corrente durante una possibile partenza non resta traccia; alla riaccensione la partenza viene riconosciuta da lì.
- Partenze e soste precedenti all'attivazione non vengono annotate, nemmeno dopo.
- Valgono anche qui i [limiti di M2](m2-gps-odometer.md#che-cosa-si-perde): per esempio, una coda a passo d'uomo può risultare una sosta.

Si annotano solo partenze e soste, senza dover rileggere: funziona anche dopo uno spegnimento. Fine sosta e viaggio nuovo si ricavano alla
lettura. Senza modulo GPS restano i rifornimenti manuali, senza ora né posizione.

## Come si ricostruisce il diario

Regole per l'app. Il riferimento, con i test, è `lib/diary_reader`; **non fa parte del firmware**. Le righe si leggono in ordine di numero.

- `DP` dopo una sosta la chiude. Se la sosta è durata 4 ore o più, o il viaggio era finito, inizia un viaggio nuovo; altrimenti continua.
- La durata è la differenza tra le ore; se una manca, vale `m`.
- `DP` senza una sosta in corso continua il viaggio aperto: è un riavvio in marcia.
- `TE` chiude il viaggio all'inizio dell'ultima sosta.
- Di più `RD` per lo stesso rifornimento vale, campo per campo, l'ultimo valore presente.
- Un rifornimento è completo con litri, costo, chilometri del cruscotto e pieno sì o no.

### Calcoli

Per l'app, solo con dati completi. Il M5Stack non li mostra.

- **euro/litro:** servono litri e costo.
- **l/100 km ed euro/km:** da pieno a pieno. Servono due pieni con chilometri del cruscotto crescenti. I rifornimenti
  parziali in mezzo si sommano; se uno è ancora da completare, il risultato non viene mostrato.

## Righe del diario

Ogni fatto è una riga di testo, sempre aggiunta in fondo. **Sulla microSD arriva solo cifrata**, nel file descritto in
[Formato](m3-privacy.md#formato-versione-1). Questa è la riga prima della cifratura:

```text
S1;<numero>;<ora UTC in secondi, 0 se ignota>;<tipo>[;campo=valore...]
```

| Tipo | Significato | Campi |
|---|---|---|
| `DP` | partenza: chiude la sosta e, se serve, apre un viaggio | `p` posizione, `o` odometro stimato in metri, `m` minuti di sosta se manca l'ora |
| `TE` | fine viaggio, all'inizio della sosta in corso | |
| `ST` | sosta | `p`, `o` |
| `GP` | il proprietario ha proseguito dopo una perdita di righe | |
| `RF` | rifornimento | `p`, `o` |
| `RD` | dati del rifornimento | `r` rifornimento, `l` centilitri, `c` centesimi, `k` km reali, `f` pieno 1/0 |

`p` è latitudine,longitudine in decimilionesimi di grado. Tipi e campi sconosciuti si ignorano: le note e le soste trasformate in
rifornimento, che oggi il M5Stack non scrive, potranno aggiungersi così. Nessun controllo interno: l'integrità è garantita dal MAC.
Correggere un dato significa aggiungere un altro `RD`: vale l'ultimo.

### Righe scritte dal telefono

L'[app Android](../apps/android-companion/README.md#senza-m5stack) può tenere un diario proprio, senza M5Stack: stesso file, stesse righe, un solo
scrittore, il telefono. Aggiunge due campi, che gli altri lettori ignorano:

| Campo | Significato |
|---|---|
| `a=1` | riga scritta dal telefono. Solo un file in cui **tutte** le righe lo hanno si può continuare su un altro telefono |
| `n` | nome del luogo su `DP`, `ST`, `RF`, codificato come in un indirizzo web (`Lago+Blu`), al massimo 87 caratteri dopo la codifica |

In queste righe `o` viene dai chilometri scritti a mano dal cruscotto, non da una stima GPS. Un rifornimento si può aggiungere in ritardo: se tutti
hanno l'ora, per i consumi vale l'ordine di tempo e non quello di numero. **L'app web usa ancora l'ordine di numero:** in quel caso può
mostrare un consumo diverso, finché non avrà la stessa regola.

### Se manca corrente durante una scrittura

- Non si riscrive mai una riga già salvata: i dati vecchi non sono a rischio per colpa di SCBB.
- Una riga spezzata non supera il MAC e viene ignorata. La scrittura successiva va a capo prima di iniziare.
- Una riga rovinata non ferma la lettura delle altre.
- Dopo ogni scrittura si ricontrolla la dimensione del file. Se non torna, il rifornimento risponde "NON SALVATO".

I test tagliano l'ultima riga cifrata in **ogni byte possibile** e corrompono **ogni byte** delle righe, uno alla volta: la modifica viene
sempre notata e si può continuare a scrivere.

Limite: protegge dalle scritture a metà, non dal danneggiamento del filesystem FAT o da una scheda difettosa. Una copia
ogni tanto resta necessaria.

### Controllo all'avvio

All'avvio il file viene controllato per intero, senza aprirlo: integrità di ogni riga e numeri mancanti. Dopo anni di uso i tempi andranno
misurati.

## Privacy

Il diario contiene **posizioni e orari reali**. Resta solo sulla microSD, cifrato: nessuna rete, nessun contenuto nel log seriale.
Non allegarlo comunque a segnalazioni o commit. [Che cosa protegge e che cosa no](m3-privacy.md#da-che-cosa-protegge).

Le versioni di prova precedenti scrivevano `/scbb/diario.txt` **in chiaro**. Questa non lo legge e non lo cancella: se esiste,
eliminalo dal computer.

## Da verificare sul M5Stack

- [x] Una microSD FAT32 viene letta e scritta. Provata una da 32 GB, oltre i 16 GB indicati da M5Stack come massimo.
- [ ] Display e scheda convivono: nessun disturbo sullo schermo durante il salvataggio.
- [ ] Le verifiche su [cifratura e recupero](m3-privacy.md#da-verificare-sul-m5stack).
- [ ] Spegnere mentre salva, più volte: le altre righe si aprono con `tools/diary_reference.py`.
- [ ] Una giornata vera: partenze e soste corrispondono al ricordo.
