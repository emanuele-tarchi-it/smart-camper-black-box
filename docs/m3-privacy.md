# M3: diario cifrato, PIN e recupero

**Stato: compilato e coperto da test nativi. Mai provato su un M5Stack o una microSD reali. Nessun esperto di sicurezza lo ha
ancora esaminato:** i test mostrano che fa ciò che è descritto qui, non che sia inattaccabile.

Decisione di Emanuele Tarchi, 25 dicembre 2026: dopo l'attivazione il diario è **sempre** cifrato. Nessun ripiego in chiaro, nessuna
porta di servizio.

![](img/m3-spento.png) ![](img/m3-consenso.png) ![](img/m3-bloccato.png)

Immagini disegnate su PC con dati inventati.

## In breve

| Situazione | Che cosa succede |
|---|---|
| Prima dell'attivazione | nulla viene scritto sulla microSD; BMS, GPS e odometro funzionano |
| Dopo l'attivazione | partenze, soste e rifornimenti sono cifrati e registrati **senza chiedere nulla**, anche dopo un riavvio |
| Per leggere, completare un rifornimento, vedere i consumi | serve il PIN |
| 5 minuti senza premere, partenza o "Blocca adesso" | si blocca di nuovo; continua a registrare |
| Manca la microSD, la chiave, il file o le sue ultime righe | **registrazione sospesa**: lo dice la pagina, e altrove il pulsante diventa `DIARIO !` |

## Attivazione

Pagina DIARIO, pulsante MENU, "Attiva il diario cifrato". Solo da fermi. Serve la microSD inserita.

1. Quattro schermate spiegano che cosa viene salvato, il PIN, che cosa succede perdendo il codice e dove tenerlo.
2. La domanda "Attivare il diario?" ha già evidenziato **No**.
3. PIN di 6 cifre, due volte. Sono rifiutate le cifre tutte uguali o in fila.
4. **Codice di recupero**: un QR e, con il pulsante PAROLE, le stesse 12 parole. Fai una **foto**.
5. Tre domande a caso ("Qual è la parola 7?") provano che la foto è leggibile. Un errore annulla tutto e quel codice non vale più.

Solo dopo l'ultima risposta corretta vengono salvate le chiavi e creato il file. Uscire, aspettare 10 minuti, partire o togliere corrente
prima di allora non attiva nulla.

## Il codice di recupero

Serve se dimentichi il PIN o se il M5Stack si rompe. **Senza codice e senza PIN il diario è perso per sempre.**

- Il QR contiene la scritta `SCBB` e le 12 parole, in testo. Il Core Basic non ha una fotocamera: per recuperare, leggi il QR con il
  telefono e scegli le parole con i pulsanti. Bastano le prime lettere.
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

| Chi ha | Può leggere il diario? |
|---|---|
| solo la microSD | no |
| solo il M5Stack | no: il diario sta sulla scheda |
| M5Stack e microSD, usando i pulsanti | solo indovinando il PIN; dopo 5 errori attese da 30 secondi a 15 minuti |
| M5Stack e microSD, e sa estrarre la memoria interna | **probabilmente sì**: può provare al computer il milione di PIN possibili |
| microSD e codice di recupero | sì |
| il M5Stack sbloccato in mano | sì, finché non si blocca |

Altri limiti:

- La memoria interna dell'ESP32 non è cifrata. Attivarne la cifratura è irreversibile e toglierebbe al proprietario il controllo del
  suo dispositivo: non è stato fatto.
- Chi può sostituire il firmware può farsi dire il PIN la volta successiva.
- Sulla scheda si vedono quanti eventi ci sono e la dimensione del file, non quali né quando.
- Posizione e odometro restano visibili nella pagina GPS, e l'ultimo odometro è in chiaro nella memoria interna, come in M2.
- La cancellazione completa della flash elimina le chiavi: dopo serve il codice. Un normale caricamento del firmware le conserva.

## Se qualcosa non torna

| Schermata | Significato | Che cosa fare |
|---|---|---|
| Senza microSD | assente o illeggibile | inseriscila e apri MENU |
| Diario non trovato | scheda diversa, o file cancellato | rimetti quella giusta, oppure "Prosegui lo stesso" con il PIN |
| Mancano delle righe | il file è più corto dell'ultima volta | come sopra; le righe perse non tornano |
| Chiave illeggibile | memoria interna rovinata | "PIN dimenticato", poi il codice |

La scheda tolta viene scoperta alla prima scrittura. Righe rovinate o mancanti nel mezzo non fermano la registrazione: dopo lo sblocco il
loro numero compare nel log seriale, senza contenuto.

## Formato, versione 1

File `/scbb/<nome>.dia`, testo, una riga per evento, **solo aggiunte in fondo**. `<nome>` sono 8 cifre esadecimali ricavate dalla chiave
pubblica. Un diario nuovo usa un altro file e non tocca il vecchio.

```text
SCBB-DIARIO;1;<nome>
E1;<numero>;<testo sigillato>;<MAC>
```

Base64 nella variante URL senza riempimento. Tutte le funzioni sono di [libsodium](https://doc.libsodium.org/), già inclusa nel framework
ESP32; il codice non contiene algoritmi propri.

| Passo | Funzione |
|---|---|
| Testo: riga `S1;…` di [M3](m3-trip-diary.md), portata a multipli di 128 byte | `sodium_pad` |
| Testo sigillato, con una chiave usa e getta per riga | `crypto_box_seal` (X25519, XSalsa20-Poly1305) |
| MAC su `E1;<numero>;<testo sigillato>` | `crypto_auth` (HMAC-SHA-512-256) |

I numeri crescono e non si riusano. Un byte cambiato, una riga estranea o rinumerata non supera il MAC; un vuoto nei numeri indica righe
mancanti. L'ultimo numero scritto è anche nella memoria interna: così si riconosce un file accorciato o sostituito con una copia vecchia.
Su un M5Stack nuovo questo confronto non è possibile fino alla prima scrittura.

### Chiavi

```text
codice (128 bit casuali = 12 parole BIP-39, elenco italiano)
  └─ BLAKE2b, chiave "SCBB diario chiave v1" ─► principale (32 byte)
       ├─ crypto_kdf 1, "scbbbox1" ─► coppia X25519 (crypto_box_seed_keypair)
       └─ crypto_kdf 2, "scbbmac1" ─► chiave del MAC
```

Le 12 parole usano codifica e controllo BIP-39, **non** la sua derivazione per portafogli: non vanno inserite in un portafoglio.

| Dove | Che cosa |
|---|---|
| Memoria interna, in chiaro | chiave pubblica, chiave del MAC, segreto casuale di 32 byte: **non** bastano per leggere |
| Memoria interna, cifrato | il codice, con `crypto_secretbox`; la chiave unisce con BLAKE2b il segreto interno e il PIN passato in Argon2id (32 KB, 24 passaggi) |
| RAM | il codice durante attivazione e recupero; la chiave privata solo mentre si rilegge il file; il diario finché è sbloccato |
| microSD, log | nulla |

Se manca la memoria per Argon2id lo sblocco fallisce con un messaggio: non esiste un calcolo ridotto. I numeri casuali vengono dal
generatore hardware dell'ESP32, a Bluetooth acceso.

## Tempi e memoria

Stime, **da misurare sul Core Basic**: il log scrive `operazione in N ms` e `diario riletto in N ms`.

- Registrare un evento: meno di 0,2 secondi. PIN e attivazione: meno di 1 secondo, con 32 KB di RAM occupati per un istante.
- Sblocco: decine di millisecondi per riga, senza fermare display e BMS. Con migliaia di eventi può richiedere **un minuto o più**.

## Da verificare sul M5Stack

- [ ] Prima dell'attivazione la microSD resta senza file in `/scbb`, anche dopo un giro con GPS.
- [ ] Il QR si fotografa e si legge; le 12 parole coincidono.
- [ ] Riavvio: registra da solo, `DIARIO CIFRATO`, e il PIN riapre tutto.
- [ ] Aprendo il file al computer si vedono solo righe `E1;`.
- [ ] Togliere la scheda, rimetterla, usarne una vuota.
- [ ] Recupero con le 12 parole, dopo aver cancellato la flash. **Con un diario di prova.**
- [ ] Tempi di sblocco e memoria libera minima nel log.
