# Piano di unione

> **Fotografia del 22 dicembre 2026, superata.** Le PR n. 1, 4, 5, 6 e 7 sono unite con *merge commit*. Restano utili le istruzioni per cambiare base e per annullare un'unione. Stato di oggi: [roadmap](../roadmap.md).


**Nessuna unione è stata fatta.** Il piano parte solo dopo la prova M1 riuscita. Le unioni le fa Emanuele.

## Che cosa è stato provato, su una copia usa e getta

| Simulazione | Risultato |
|---|---|
| Pila con unione normale (*merge commit*): 1, 4, 5, 6, 7, 8 | nessun conflitto; test 31, 46, 68, 95, 111, 111 |
| Poi 11, 10 e 9 | nessun conflitto, 111 test del firmware |
| Pila con *squash* | **conflitto subito**, alla PR n. 4, su 12 file |
| Una correzione ipotetica in M1, propagata fino alla PR n. 8: quattro casi nel codice | nessun conflitto |
| La stessa, nella tabella di stato del `README.md` | conflitto nella PR n. 8, piccolo |

Sono simulazioni sui commit del 22 dicembre. Una correzione vera può toccare altri punti.

**Regola: usare sempre "Create a merge commit". Mai "Squash and merge" o "Rebase and merge"** per la pila.

## Quanto unire

La roadmap della PR n. 8 chiede una prova reale **prima** di unire M2 (G4) e M3 (G5). L'ordine deciso ora unisce la pila dopo M1. Le
due cose non coincidono.

| Opzione | Pro | Contro e rischi |
|---|---|---|
| A. Solo M1 e M1b; il resto quando è provato | `main` contiene solo cose provate | anche i **documenti** restano fuori, perché la PR n. 8 poggia su M4; la pila resta aperta a lungo |
| **B. Tutta la pila, a due condizioni** | una base sola, roadmap pubblica, niente propagazioni | `main` contiene codice non provato: va detto chiaramente |
| C. Rifare la PR dei documenti senza la pila | documenti subito pubblici | lavoro doppio, due versioni da allineare |

**Deciso da Emanuele [E]: B**, sempre con *merge commit*. Condizioni:

1. il [privacy gate di M3](m3-privacy-gate.md) è realizzato **prima** di unire la PR n. 6, altrimenti `main` conterrebbe un firmware che può scrivere
   posizioni in chiaro;
2. la checklist di M1 si ripete sul firmware finale. Release e stato pubblico riguardano solo ciò che è **realmente provato**, non tutto
   `main`.

Che cosa resta spento di norma: il **GPS**, perché il pin non è configurato. Il **diario** invece si attiva appena c'è una microSD.

## I passi

| Passo | PR | Prima di unire | Dopo |
|---|---|---|---|
| **0** | | M1 provata, con checklist e log ripulito; copia locale del repository | |
| **1** | **n. 1** M1 → `main` | correzioni della prova in M1; CI verde | propaga le correzioni; cambia la base della n. 4 in `main` |
| **2** | **n. 4** M1b → `main` | M1b caricata e provata sul BMS: allarmi, riconnessione | **release**; cambia la base della n. 5 |
| **3** | **n. 5** M2 → `main` | il firmware **senza** GPS supera ancora la checklist M1 | cambia la base della n. 6 |
| 🔒 | | **privacy gate realizzato** | |
| **4** | **n. 6** M3 → `main` | gate superato; prova senza microSD e con una scheda vuota | cambia la base della n. 7 |
| **5** | **n. 7** M4 → `main` | CI verde: è solo logica, non entra nel firmware | cambia la base della n. 8 |
| **6** | **n. 8** documenti → `main` | aggiornare la roadmap: PR n. 9, 10, 11, nuovo ordine, risultati di M1 | firmware finale ricaricato, checklist M1 ripetuta |

**Indipendenti dalla pila**, tutte con base `main`:

| PR | Quando [P] |
|---|---|
| n. 11, kit nome e logo, e questa | quando Emanuele le approva: solo documenti |
| n. 10, Victron | dopo V1, prova con annunci reali |
| n. 9, Android | dopo A1, prova su telefono e BMS reali |

## Come cambiare base senza sorprese

1. Unisci la PR con *Create a merge commit*. **Non cancellare il branch** subito.
2. Nella PR successiva: *Edit* accanto al titolo, poi cambia la base in `main`.
3. Controlla l'elenco dei file: devono restare solo quelli di quella milestone. Se ne compaiono molti di più, **fermati**.
4. Cambiare la base non fa ripartire la CI. Premi *Update branch*, o aggiungi un commit, e aspetta il verde.
5. Cancella i branch solo alla fine di tutto.

**Per propagare una correzione di M1:** si unisce M1 dentro M1b, M1b dentro M2, e così via, un branch alla volta con la sua CI.
Modificare il `README.md` una volta sola, nella PR n. 8, evita il conflitto trovato nella simulazione.

## Dopo ogni unione

- [ ] La CI di `main` è verde: Linux e macOS, firmware compilato.
- [ ] Il numero di test è quello atteso: 31, 46, 68, 95, 111, 111. Meno test vuol dire che si è perso qualcosa.
- [ ] Nessun avviso del controllo privacy.
- [ ] La memoria usata non è cresciuta senza motivo.
- [ ] Il firmware di `main` si avvia sul M5Stack e legge il BMS. Dal passo 3 bastano cinque minuti.
- [ ] La PR successiva mostra solo i propri file.

## Se qualcosa va storto

Fermarsi, non unire altro. Un *merge commit* si annulla con **Revert**, che crea una PR nuova. Mai forzare `main` né riscriverne la storia.
Attenzione: dopo un *Revert*, riunire lo stesso branch non riporta le modifiche; bisogna annullare il *Revert*.

## Release onesta [P]

Etichetta sul passo 2, per esempio `v0.1.0`. Il testo dice: provata su **un** M5Stack e **un** BMS, con data; come si ripete la prova; che
cosa non è incluso; che cosa in `main` **non** è provato; nessuna garanzia oltre la GPL e nessun uso come sistema di sicurezza. Se la
prova è parziale si chiama *pre-release*.
