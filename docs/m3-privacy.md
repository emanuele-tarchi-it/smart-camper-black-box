# M3: diario cifrato in sola scrittura

**Stato: coperto da test nativi. Attivazione, riavvio e scrittura cifrata [provati su un M5Stack](m3-hardware-results.md), con un diario
di prova. Nessun esperto di sicurezza lo ha ancora esaminato:** le prove mostrano che fa ciò che è descritto qui, non che sia
inattaccabile.

**L'app che legge il diario è [M5](m5-app.md): una prima versione, non ancora provata con un diario scritto dal M5Stack.** Fino ad allora
**usa solo diari di prova.**

Decisione di Emanuele Tarchi, 25 dicembre 2026: nessun PIN sul M5Stack. Il dispositivo scrive soltanto; si legge nell'app.
Dopo l'attivazione il diario è **sempre** cifrato, senza ripieghi in chiaro e senza porte di servizio.

![](img/m3-spento.png) ![](img/m3-consenso.png) ![](img/m3-attivo.png)

Immagini disegnate su PC con dati inventati.

## Che cosa può leggere il M5Stack

| Dato | Il M5Stack |
|---|---|
| Viaggi, soste, posizioni, orari, litri, costi già scritti | **non può leggerli**: non possiede la chiave, nemmeno quando è acceso |
| Il codice di recupero, dopo l'attivazione | **non può leggerlo**: non lo conserva |
| Quante righe ci sono, se sono integre, se ne mancano | sì |
| Il numero di riga dell'ultimo rifornimento da completare | sì: solo il numero, senza ora, luogo o chilometri |
| Posizione, velocità e odometro di **adesso** | sì, nella pagina GPS come in M2; l'odometro resta in chiaro nella memoria interna |

Gli eventi passano dalla RAM per il tempo di cifrarli. Ora e luogo dell'ultima partenza e dell'ultima sosta restano in RAM fino allo
spegnimento, perché servono a riconoscere il movimento: mai sul display né nel log. Chi estraesse la RAM a dispositivo acceso vedrebbe
quelli, non lo storico.

## In breve

| Situazione | Che cosa succede |
|---|---|
| Prima dell'attivazione | nulla viene scritto sulla microSD; BMS, GPS e odometro funzionano |
| Dopo l'attivazione | partenze, soste e rifornimenti sono cifrati e registrati **senza chiedere nulla**, anche dopo un riavvio |
| Manca la microSD, la chiave, il file o le sue ultime righe | **registrazione sospesa**: lo dice la pagina, e altrove il pulsante diventa `DIARIO !` |

## Attivazione

Pagina DIARIO, pulsante MENU, "Attiva il diario cifrato". Solo da fermi, con la microSD inserita.

1. Quattro schermate spiegano che cosa viene salvato, come si leggerà, che cosa succede perdendo il codice e dove tenerlo.
2. La domanda "Attivare il diario?" ha già evidenziato **No**.
3. **Codice di recupero**: un QR e, con il pulsante PAROLE, le stesse 12 parole. Fai una **foto**.
4. Tre domande a caso ("Qual è la parola 7?") provano che la foto è leggibile. Un errore annulla tutto e quel codice non vale più.

Solo dopo l'ultima risposta corretta viene creato il file e, dopo averlo riletto, vengono salvate le chiavi. Uscire, aspettare 10 minuti, partire o togliere corrente
prima di allora non attiva nulla.

### Se l'attivazione non riesce

La schermata `NON ATTIVATO (E…)` indica il passaggio fallito. Quel codice non vale: si ricomincia con uno nuovo.

| Numero | Passaggio | Che cosa fare |
|---|---|---|
| E1 | cifratura | riavvia |
| E2 | microSD non leggibile | controlla che sia inserita e FAT32 |
| E3 | file non creato, o scrittura non confermata | spazio libero, scheda protetta o difettosa |
| E4 | file creato ma non riletto uguale | scheda difettosa o contatto incerto |
| E5, E6, E7 | memoria interna: numero di riga, rifornimento, chiavi | non è la microSD: riavvia e, se si ripete, segnalalo |

Il log seriale riporta ogni passaggio (`attivazione E3, file creato: ok`), senza chiavi, codice, nome del file o posizioni. Il file
incompleto viene tolto subito; `E8` nel log dice se non è stato possibile. Se c'era già un diario attivo, resta quello.

Se manca la corrente a metà può restare un file `.dia` di 23 byte, con la sola prima riga. Il M5Stack **non** lo cancella da solo, perché
potrebbe essere il diario ancora vuoto di un altro dispositivo. Se non è tuo o non è attivo, eliminalo dal computer: non contiene eventi.

## Il codice di recupero

È l'**unica** chiave che apre il diario. **Perso il codice, il diario è perso per sempre**, anche con il M5Stack in mano. In quel caso
"Ho perso il codice" inizia un diario nuovo con un codice nuovo; il vecchio file resta dov'è.

- Il QR contiene la scritta `SCBB1` e le 12 parole, in testo.
- **Il codice non contiene il diario.** Se si rompe la microSD i dati sono persi: copiala ogni tanto. La copia resta cifrata.
- **Non aprire ricerche web** proposte da chi legge il QR: alcune app cercano in rete il testo trovato, e così il codice arriverebbe a un
  motore di ricerca. Per questo la schermata chiede una foto.
- È mostrato soltanto durante l'attivazione, mai nel log né in altre schermate. È l'unica eccezione alla regola "nessuna chiave sul
  display".

### Tenerlo in un cloud personale

È una scelta possibile e di chi usa SCBB; Emanuele l'ha accettata per il proprio iCloud. Rischio che resta:

- chi entra nell'account ottiene il codice. Da solo non basta: gli serve anche la microSD, o una sua copia. **Non tenere nello stesso
  account anche la copia della microSD;**
- usa la verifica in due passaggi e, se il servizio lo permette, limita l'accesso dal web;
- di norma le foto in iCloud **non** sono cifrate da un capo all'altro: lo diventano attivando la Protezione avanzata dei dati di Apple;
- foto, backup e album condivisi possono copiare l'immagine altrove. Una copia su carta non ha questo problema, ma ne ha altri.

## Da che cosa protegge

| Chi ha | Può leggere il diario già scritto? |
|---|---|
| solo la microSD | no |
| solo il M5Stack, anche estraendone la memoria interna | no |
| M5Stack **e** microSD | no |
| microSD, o una copia, **e** codice di recupero | **sì** |

Altri limiti:

- Chi può sostituire il firmware può registrare in chiaro gli eventi **futuri**, o farsi mostrare un codice scelto da lui a una nuova
  attivazione. Quelli già scritti restano chiusi.
- Chi ha in mano il M5Stack può **aggiungere** eventi falsi, con i pulsanti o con le chiavi della memoria interna, e cancellare il file.
  Il MAC protegge da chi ha solo la scheda.
- Sulla scheda si vedono quanti eventi ci sono e la dimensione del file, non quali né quando.
- La cancellazione completa della flash elimina le chiavi: per registrare ancora si attiva un diario nuovo. Il vecchio si legge sempre
  con il suo codice. Un normale caricamento del firmware le conserva.

## Se qualcosa non torna

| Schermata | Significato | Che cosa fare |
|---|---|---|
| Senza microSD | assente o illeggibile | inseriscila e apri MENU |
| Diario non trovato | scheda diversa, o file cancellato | rimetti quella giusta, oppure "Prosegui lo stesso" |
| Mancano delle righe | il file è più corto dell'ultima volta | come sopra; le righe perse non tornano |
| Chiave illeggibile | memoria interna rovinata | "Diario nuovo", con un codice nuovo |

La scheda tolta viene scoperta alla prima scrittura. Righe rovinate o mancanti nel mezzo non fermano la registrazione: il loro numero
compare nel log seriale, senza contenuto.

## Formato, versione 1

File `/scbb/<nome>.dia`, testo, una riga per evento, **solo aggiunte in fondo**. Un diario nuovo usa un altro file.

```text
SCBB-DIARIO;1;<nome>
E1;<numero>;<testo sigillato>;<MAC>
```

Base64 nella variante URL senza riempimento. Tutte le funzioni sono di [libsodium](https://doc.libsodium.org/), già inclusa nel framework
ESP32; il codice non contiene algoritmi propri.

| Passo | Funzione |
|---|---|
| Testo: riga `S1;…` di [M3](m3-trip-diary.md#righe-del-diario), portata a multipli di 128 byte | `sodium_pad` |
| Testo sigillato, con una chiave usa e getta per riga | `crypto_box_seal` (X25519, XSalsa20-Poly1305) |
| MAC su `E1;<numero>;<testo sigillato>` | `crypto_auth` (HMAC-SHA-512, primi 32 byte) |

I numeri crescono e non si riusano. Un byte cambiato, una riga estranea o rinumerata non supera il MAC; un vuoto nei numeri indica righe
mancanti. L'ultimo numero scritto è anche nella memoria interna: così il M5Stack riconosce un file accorciato o sostituito con una copia
vecchia. L'app, con il solo file, **non** può accorgersi che mancano le ultime righe.

### Chiavi

```text
codice (128 bit casuali = 12 parole BIP-39, elenco italiano)
  └─ BLAKE2b a 32 byte, chiave "SCBB diario chiave v1" ─► principale
       ├─ crypto_kdf 1, "scbbbox1" ─► seme ─► crypto_box_seed_keypair ─► pubblica e privata
       └─ crypto_kdf 2, "scbbmac1" ─► chiave del MAC
nome del file = primi 4 byte, in esadecimale, di BLAKE2b a 16 byte della chiave pubblica
```

Le 12 parole usano codifica e controllo BIP-39, **non** la sua derivazione per portafogli: non vanno inserite in un portafoglio.

| Dove | Che cosa |
|---|---|
| Memoria interna del M5Stack | chiave pubblica, chiave del MAC, ultimo numero scritto, numero del rifornimento da completare |
| RAM del M5Stack | il codice, solo durante l'attivazione, poi cancellato |
| microSD, log | nessuna chiave |

I numeri casuali vengono dal generatore hardware dell'ESP32, a Bluetooth acceso.

## Lettura nell'app (M5)

Procedura completa, in ordine, seguita da [M5](m5-app.md).

1. **Codice.** Inquadrare il QR dentro l'app, senza passare da altri lettori, oppure scrivere le parole. Togliere `SCBB1`; ogni parola
   vale 11 bit (posizione nell'elenco, da 0). I primi 128 bit sono il codice; gli ultimi 4 devono coincidere con l'inizio del suo SHA-256.
2. **Chiavi.** Derivarle come sopra. Il nome calcolato deve coincidere con quello nella prima riga: altrimenti è un altro diario.
3. **File.** Aprirlo in **sola lettura**. Saltare le righe vuote. Per ogni riga `E1`:
   1. controllare il MAC sul testo ASCII che precede l'ultimo `;`;
   2. aprire con `crypto_box_seal_open`, poi `sodium_unpad` a 128 byte;
   3. il testo deve iniziare con `S1;` e lo stesso numero della riga.
4. **Errori.** Una riga che non passa si conta e si salta, senza fermarsi. Mostrare quante sono e quali numeri mancano.
5. **Significato.** Applicare le [regole del diario](m3-trip-diary.md#come-si-ricostruisce-il-diario). I tipi sconosciuti si ignorano.

Oltre all'app, nel repository ci sono due riferimenti: `lib/diary_reader`, usato dai test e **non compilato nel firmware**, e
`tools/diary_reference.py`, scritto a partire da questa pagina. Il secondo serve anche per la prova hardware, **solo con diari di prova**:
le parole passano da un computer.

### Vettore di prova

Codice pubblico e posizione inventata, in mezzo all'oceano. **Non usarlo mai per un diario vero.**

```text
codice   = accadere arazzo satira america gonfio motto camerata duomo anca indole motivato briglia
entropia = 0102030405060708090a0b0c0d0e0f10
pubblica = e7f33fd83a95564c15e1276fa937361f3e96d5eade5fd809ffedb940753ef170
mac      = e973e9e8d7c0ec076a5ee2f2fe2f108ec970b2716b2e92bda365a765f01ababe
nome     = f3894d01
testo    = S1;1;1800000000;RF;p=5000000,-12500000;o=1000
riga     = E1;1;KgSDhoMCJB2KGO_f229R3EvbvAsAHM6ncIMRzM3KXGwcSUfuputB7zad3qdl-YSrwJiNyDgb9yVtErZKHsImQUXbVIGgu1iocEFhZrvU_1xzl_-tUp0vNqsB5GetozY9n5DXXE6DRFlWu9SLfk2k7teLSxCu3KXMZbvBYUYFqDNjkN1CFN5CzDqOsyv2SlTJFevMYPTVyGwvdqYfHeUIwRvBIAILyHJbZirw2SMRI54;cQMl6nlvTcHqULWs3XrBhn5_hVJeEUkoRbR1rOGNpCE
```

### Custodia del codice sul telefono

M5 **non conserva** il codice: si inserisce ogni volta. Le regole seguenti valgono se un'app futura lo conserverà.

- Conservarlo cifrato con una chiave di Android Keystore che chieda impronta o blocco schermo, ed escluderlo dai backup dell'app.
- Tenere in memoria i dati decifrati; non scriverli in chiaro su disco né nei log. Vietare gli screenshot nelle schermate del codice.
- Se il telefono si perde o le impronte cambiano, si inserisce di nuovo il codice.

### Decisioni prese ora e rinviabili

| Prima di usare un diario vero | Rinviabile a M5 |
|---|---|
| algoritmi, derivazione, formato delle righe | schermate e tecnologia dell'app |
| numeri mai riusati | come arriva il file al telefono: scheda, cavo, Bluetooth |
| **un solo scrittore per file:** l'app non modifica mai quello del M5Stack | dove l'app tiene completamenti e note, e la loro copia di sicurezza |
| il codice apre il file senza bisogno del M5Stack | esportazione `.scbb`, che è un altro formato con altre chiavi |

M5 è una pagina web, la stessa per iPhone, Android e PC. Completamenti: [file di correzioni](m5-app.md#formato-delle-correzioni-versione-1) separato, stesse chiavi.

## Riaprire un diario di prova da Windows

`tools/diary_reference.py` controlla che le righe scritte dal M5Stack si aprano con il codice. **Solo con diari di prova:** le parole
passano da un computer. Lo strumento non usa la rete, non salva il codice e non scrive sulla microSD. Senza `--show` non mostra il contenuto.

Serve [PyNaCl](https://pynacl.readthedocs.io/), che contiene già libsodium: si installa nell'ambiente Python della
[guida Windows](m1-hardware-test-windows.md), senza altri programmi. Versioni e impronte sono bloccate in `tools/requirements-diary.txt`.
In PowerShell:

```powershell
cd C:\vanlibre\scbb
..\venv\Scripts\python -m pip install --only-binary :all: -r tools\requirements-diary.txt
..\venv\Scripts\python tools\diary_reference.py --self-test
```

Devono comparire dieci righe `ok`. Poi, con la microSD nel computer:

```powershell
$sd = Get-PSDrive -PSProvider FileSystem | Where-Object { Test-Path "$($_.Root)scbb\*.dia" } | Select-Object -First 1
..\venv\Scripts\python tools\diary_reference.py "$($sd.Root)scbb"
```

Chiede le 12 parole una alla volta, senza mostrarle, e sceglie da solo il file di quel codice. Esito atteso, con `X` maggiore di zero:

```text
righe aperte X, rovinate o estranee 0, numeri mancanti 0
```

Con `X` uguale a zero il diario è ancora vuoto e la prova non dice nulla: registra un rifornimento e ripeti. Dopo la prova, prima di un
diario vero, attivane uno nuovo.

## Tempi e memoria

Stime, **da misurare sul Core Basic**: il log scrive `controllo del file in N ms` e `operazione in N ms`.
Registrare un evento dovrebbe richiedere meno di 0,2 secondi. Il controllo all'avvio cresce con il file.

## Da verificare sul M5Stack

Esiti e limiti: [prova su hardware](m3-hardware-results.md).

- [x] Attivazione: `DIARIO ATTIVO`.
- [ ] Prima dell'attivazione la microSD resta senza file in `/scbb`, anche dopo un giro con GPS.
- [ ] Il QR si fotografa e si legge; le 12 parole coincidono.
- [x] Riavvio: registra da solo, `DIARIO CIFRATO`, senza chiedere nulla.
- [x] Aprendo il file al computer si vedono solo l'intestazione e righe `E1;`.
- [x] `tools/diary_reference.py` apre tutte le righe con il codice. **Con un diario di prova**, poi se ne attiva uno nuovo.
- [ ] Rifornimento, spegnimento, "Completa l'ultimo".
- [ ] Togliere la scheda, rimetterla, usarne una vuota.
- [ ] Tempi e memoria libera minima nel log.
