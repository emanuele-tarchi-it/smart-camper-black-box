# M3: diario di viaggio e rifornimenti da completare

**Stato: compilata e coperta da test nativi con una scheda simulata. Mai provata su microSD, GPS o camper reali.**

> [!WARNING]
> **Non usare in viaggio.** Con GPS e microSD il diario scrive posizioni e orari **in chiaro**. La cifratura di norma è
> decisa ma ancora da progettare: [decisione n. 4](decisions.md).

![](img/m3-diario.png) ![](img/m3-menu.png) ![](img/m3-litri.png)

Immagini disegnate su PC con dati inventati.

## Uso

La pagina DIARIO si raggiunge con A e C. Se ci sono rifornimenti da completare, il pulsante che porta lì mostra quanti:
`DIARIO 2`. Il pulsante B apre il menu, solo da fermi. Dentro il menu A è SU, C è GIÙ, B è OK.

| Voce | Cosa fa |
|---|---|
| Rifornimento adesso | Salva subito ora, posizione e odometro stimato. Un solo OK |
| Da completare: n | Litri, costo, chilometri del cruscotto, pieno sì o no |
| Era un rifornimento | Trasforma una sosta passata, con l'ora e i chilometri di allora |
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

Senza segnale GPS non viene deciso nulla: una galleria non è una sosta. Senza modulo GPS restano i rifornimenti manuali,
senza ora né posizione.

Le note esistono nel formato e nella logica, ma con tre pulsanti non si scrive un testo: l'inserimento arriverà con M5.

## Calcoli

Appaiono solo con dati completi.

- **euro/litro:** servono litri e costo.
- **l/100 km ed euro/km:** da pieno a pieno. Servono due pieni con chilometri del cruscotto crescenti. I rifornimenti
  parziali in mezzo si sommano; se uno è ancora da completare, il risultato non viene mostrato.

## File sulla microSD

`/scbb/diario.txt`, testo semplice, una riga per fatto, sempre aggiunta in fondo:

```text
S1;<id>;<ora UTC in secondi, 0 se ignota>;<tipo>[;campo=valore...];*<CRC32>
```

| Tipo | Significato | Campi |
|---|---|---|
| `TS` `TE` | inizio e fine viaggio | `p` posizione, `o` odometro stimato in metri |
| `ST` | sosta | `p`, `o` |
| `SE` | fine sosta | `r` sosta, `m` minuti |
| `RF` | rifornimento | `p`, `o`, `r` sosta di origine se convertita |
| `RD` | dati del rifornimento | `r` rifornimento, `l` centilitri, `c` centesimi, `k` km reali, `f` pieno 1/0 |
| `NT` | nota | `r` evento, `t` testo con `;` `%` `*` e a capo in forma `%XX` |

`p` è latitudine,longitudine in decimilionesimi di grado. Il CRC32 copre tutto ciò che precede `;*`.
Correggere un dato significa aggiungere un altro `RD`: vale l'ultimo.

### Se manca corrente durante una scrittura

- Non si riscrive mai una riga già salvata: i dati vecchi non sono a rischio per colpa di SCBB.
- Una riga spezzata non supera il controllo e viene ignorata. La scrittura successiva va a capo prima di iniziare.
- Una riga rovinata non ferma la lettura delle altre.
- Dopo ogni scrittura si ricontrolla la dimensione del file. Se non torna, sul display appare "NON SALVATO".

I test tagliano il file in **ogni byte possibile** e ne corrompono **ogni byte**, uno alla volta, verificando che si
rilegga e che si possa continuare a scrivere.

Limite: protegge dalle scritture a metà, non dal danneggiamento del filesystem FAT o da una scheda difettosa. Una copia
ogni tanto resta necessaria.

### Memoria

In RAM restano gli ultimi 64 rifornimenti (quelli da completare hanno la precedenza) e le ultime 16 soste. Nel file
resta tutto. All'avvio il file viene riletto per intero: dopo anni di uso il tempo di avvio andrà misurato.

## Privacy

Il diario contiene **posizioni e orari reali**. Resta solo sulla microSD: nessuna rete, nessuna riga nel log seriale.
Non è cifrato: chi prende la scheda lo legge. Non allegarlo a segnalazioni o commit.

## Da verificare sul M5Stack

- [ ] Una microSD FAT32 fino a 16 GB, il massimo indicato da M5Stack, viene letta. Usane una vuota.
- [ ] Display e scheda convivono: nessun disturbo sullo schermo durante il salvataggio.
- [ ] Togliere la scheda: appare "SENZA microSD" al primo salvataggio; rimetterla e riaprire il menu la recupera.
- [ ] Spegnere mentre salva, più volte: il diario si rilegge.
- [ ] Una giornata vera: partenze e soste corrispondono al ricordo.
