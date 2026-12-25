# M3: diario di viaggio e rifornimenti da completare

**Stato: compilata e coperta da test nativi con una scheda simulata. Mai provata su M5Stack, microSD, GPS o camper reali.** Le prove di
[M1](m1-hardware-results.md), [M1b](m1b-hardware-results.md) e [M2, solo da fermo](m2-hardware-results.md), non la coprono.

**Finché non lo attivi, il diario non salva nulla.** Dopo è sempre cifrato: [attivazione, PIN, recupero e limiti](m3-privacy.md).

![](img/m3-diario.png) ![](img/m3-menu.png) ![](img/m3-litri.png)

Immagini disegnate su PC con dati inventati.

## Uso

La pagina DIARIO si raggiunge con A e C. Le voci qui sotto compaiono dopo lo sblocco con il PIN; "Rifornimento adesso" c'è anche a diario
bloccato. Da sbloccato, il pulsante che porta lì mostra quanti rifornimenti restano da completare: `DIARIO 2`. Il pulsante B apre il menu, solo da fermi. Dentro il menu A è SU, C è GIÙ, B è OK.

| Voce | Cosa fa |
|---|---|
| Rifornimento adesso | Salva subito ora, posizione e odometro stimato. Un solo OK |
| Da completare: n | Litri, costo, chilometri del cruscotto, pieno sì o no |
| Era un rifornimento | Trasforma una sosta passata, con l'ora e i chilometri di allora |
| Blocca adesso | Torna a chiedere il PIN; la registrazione continua |
| Esci | Chiude senza salvare |

Quello che non si sa si lascia a zero, o si risponde "Non li so": il rifornimento resta in attesa e si può riprendere.
L'odometro stimato non diventa mai "reale" da solo. Dopo 30 secondi senza premere, o se il camper si muove, il menu si
chiude. Litri, costo e chilometri si salvano tutti insieme all'ultima domanda: uscendo prima vanno reinseriti, ma il
rifornimento resta in attesa.

## Viaggi e soste

Vengono riconosciuti dalla velocità GPS:

| Evento | Regola proposta |
|---|---|
| Partenza | oltre 10 km/h per 15 secondi |
| Sosta | sotto 3 km/h per 5 minuti; vale l'inizio, non il quinto minuto |
| Fine viaggio | sosta di 4 ore, anche se nel frattempo si toglie corrente |

Si annotano solo partenze e soste, senza dover rileggere: funziona anche a diario bloccato e dopo uno spegnimento. Fine sosta e
viaggio nuovo si ricavano alla rilettura.

Senza segnale GPS non viene deciso nulla: una galleria non è una sosta. Senza modulo GPS restano i rifornimenti manuali,
senza ora né posizione.

Le note esistono nel formato e nella logica, ma con tre pulsanti non si scrive un testo: l'inserimento arriverà con M5.

## Calcoli

Appaiono solo con dati completi.

- **euro/litro:** servono litri e costo.
- **l/100 km ed euro/km:** da pieno a pieno. Servono due pieni con chilometri del cruscotto crescenti. I rifornimenti
  parziali in mezzo si sommano; se uno è ancora da completare, il risultato non viene mostrato.

## Righe del diario

Ogni fatto è una riga di testo, sempre aggiunta in fondo. **Sulla microSD arriva solo cifrata**, nel file descritto in
[Formato](m3-privacy.md#formato-versione-1). Questa è la riga prima della cifratura:

```text
S1;<id>;<ora UTC in secondi, 0 se ignota>;<tipo>[;campo=valore...];*<CRC32>
```

| Tipo | Significato | Campi |
|---|---|---|
| `DP` | partenza: chiude la sosta e, se serve, apre un viaggio | `p` posizione, `o` odometro stimato in metri, `m` minuti di sosta se manca l'ora |
| `TE` | fine viaggio, all'inizio della sosta in corso | |
| `ST` | sosta | `p`, `o` |
| `GP` | il proprietario ha proseguito dopo una perdita di righe | |
| `RF` | rifornimento | `p`, `o`, `r` sosta di origine se convertita |
| `RD` | dati del rifornimento | `r` rifornimento, `l` centilitri, `c` centesimi, `k` km reali, `f` pieno 1/0 |
| `NT` | nota | `r` evento, `t` testo con `;` `%` `*` e a capo in forma `%XX` |

`p` è latitudine,longitudine in decimilionesimi di grado. Il CRC32 copre tutto ciò che precede `;*`.
Correggere un dato significa aggiungere un altro `RD`: vale l'ultimo.

### Se manca corrente durante una scrittura

- Non si riscrive mai una riga già salvata: i dati vecchi non sono a rischio per colpa di SCBB.
- Una riga spezzata non supera il MAC e viene ignorata. La scrittura successiva va a capo prima di iniziare.
- Una riga rovinata non ferma la lettura delle altre.
- Dopo ogni scrittura si ricontrolla la dimensione del file. Se non torna, il rifornimento risponde "NON SALVATO".

I test tagliano l'ultima riga cifrata in **ogni byte possibile** e corrompono **ogni byte** delle righe, uno alla volta: la modifica viene
sempre notata e si può continuare a scrivere.

Limite: protegge dalle scritture a metà, non dal danneggiamento del filesystem FAT o da una scheda difettosa. Una copia
ogni tanto resta necessaria.

### Memoria

In RAM restano gli ultimi 64 rifornimenti (quelli da completare hanno la precedenza) e le ultime 16 soste. Nel file
resta tutto. All'avvio il file viene controllato per intero e allo sblocco decifrato: dopo anni di uso i tempi andranno misurati.

## Privacy

Il diario contiene **posizioni e orari reali**. Resta solo sulla microSD, cifrato: nessuna rete, nessun contenuto nel log seriale.
Non allegarlo comunque a segnalazioni o commit. [Che cosa protegge e che cosa no](m3-privacy.md#da-che-cosa-protegge).

Le versioni di prova precedenti scrivevano `/scbb/diario.txt` **in chiaro**. Questa non lo legge e non lo cancella: se esiste,
eliminalo dal computer.

## Da verificare sul M5Stack

- [ ] Una microSD FAT32 fino a 16 GB, il massimo indicato da M5Stack, viene letta. Usane una vuota.
- [ ] Display e scheda convivono: nessun disturbo sullo schermo durante il salvataggio.
- [ ] Le verifiche su [cifratura, PIN e recupero](m3-privacy.md#da-verificare-sul-m5stack).
- [ ] Spegnere mentre salva, più volte: il diario si rilegge.
- [ ] Una giornata vera: partenze e soste corrispondono al ricordo.
