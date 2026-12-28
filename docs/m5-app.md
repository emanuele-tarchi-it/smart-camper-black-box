# M5: app per leggere, completare ed esportare il diario

**Stato, 28 dicembre 2026: provata in automatico in browser veri, con diari inventati. Non ancora provata con un diario scritto da un
M5Stack, né su un iPhone o un telefono Android reali. Nessun esperto di sicurezza l'ha esaminata.** Fino ad allora: solo diari di prova.

![](img/m5-app.png)

Dati inventati, posizioni in mezzo all'oceano.

## Che cosa fa

- Apre il file `.dia` con la foto del QR o con le 12 parole.
- Mostra viaggi, soste e rifornimenti, e dice se ci sono righe rovinate o mancanti.
- Completa o corregge litri, costo, chilometri del cruscotto e pieno. Calcola euro/litro e, da pieno a pieno, consumo ed euro/km.
- Mostra il [registro energia](energy-log-format.md): entrata e uscita al giorno, carica nel tempo, cariche e scariche.
- Salva tutto in una sola [copia cifrata `.scbb`](scbb-file.md), che si riapre qui e nell'app Android.
- Esporta JSON, CSV e GPX.

È una pagina web sola, `index.html`, con dentro tutto. Nessun account, cloud, telemetria o abbonamento.

## Come aprirla

Prepararla, dal computer, con il solo Python: `python tools\build_app.py`. Il risultato è in `build\app`. In alternativa si scarica
`app-diario` dai risultati della CI su GitHub, dopo l'accesso.

| Dispositivo | Come |
|---|---|
| **PC** | doppio clic su `build\app\index.html`. Funziona senza rete |
| **Android** | copiare `index.html` sul telefono e aprirlo con Chrome dall'app File. Da verificare su un telefono vero |
| **iPhone** | **serve un indirizzo web:** iOS non esegue una pagina aperta dall'app File. Vedi sotto |

### iPhone

La via normale è pubblicare l'app su GitHub Pages, gratuito per questo repository pubblico. L'indirizzo serve solo a **consegnare l'app**: il
diario e il codice restano sul telefono. Aperta una volta in Safari, "Condividi", "Aggiungi alla schermata Home": poi si apre
anche senza rete. Lo stesso indirizzo vale per Android e PC.

**La pubblicazione è una decisione di Emanuele e non è attiva.** Dopo l'unione in `main`: Settings, Pages, Source "GitHub Actions"; poi
Actions, "Pubblica app", Run workflow. Parte solo a mano.

Per una prova prima di allora, con PC e iPhone sulla stessa rete Wi-Fi di casa:

```powershell
cd C:\vanlibre\scbb
..\venv-app\Scripts\python app\test\demo.py
python -m http.server 8000 --directory build\prova-telefono
```

`demo.py` prepara l'app e, nella cartella `prova`, un diario inventato con la foto del suo QR ([ambiente](#prove-automatiche)). In Safari:
`http://INDIRIZZO-DEL-PC:8000/prova/` per scaricare diario e foto, `http://INDIRIZZO-DEL-PC:8000` per l'app. Windows può chiedere il permesso
per la rete privata. Ctrl+C la spegne.

**Solo con un diario di prova:** senza https, chi è sulla stessa rete potrebbe sostituire la pagina. Senza https, inoltre, l'app non
si installa, non funziona senza rete e il salvataggio diventa un normale download di Safari, non il foglio di condivisione.

## Uso

1. Copia il file dalla cartella `scbb` della microSD, o leggilo da lì con un lettore. L'app lo legge soltanto.
2. Scegli il file, poi la foto del QR, oppure scrivi le 12 parole.
3. In "Rifornimenti" quelli da completare sono in cima. Quello che non sai lascialo vuoto.
4. **Salva il file di correzioni.** Finché non lo fai, un avviso resta in alto: chiudendo l'app le correzioni si perdono.
5. La volta dopo scegli insieme il diario e l'ultimo file di correzioni.

Su iPhone, da un indirizzo https, il salvataggio apre il foglio di condivisione: scegli "Salva su File". Altrove il file va nei download.

## Perché le correzioni stanno in un file a parte

Il diario ha **un solo scrittore**, il M5Stack: è una [decisione di M3](m3-privacy.md#decisioni-prese-ora-e-rinviabili). Se l'app aggiungesse righe,
userebbe numeri che il M5Stack sta per usare; e un errore durante la scrittura potrebbe rovinare l'unica copia. Quindi l'app non
modifica mai il `.dia`.

- Ogni salvataggio crea un file **nuovo**, con data e ora nel nome, e contiene anche tutte le correzioni precedenti.
- Prima di consegnarlo l'app lo riapre e lo confronta.
- Un file vecchio aggiunto per sbaglio non cancella nulla: le correzioni si uniscono, senza doppioni.
- **Il M5Stack non lo sa:** sul display il rifornimento può risultare ancora da completare.
- Copia di sicurezza: un solo file `.scbb`, oppure diario **e** correzioni. Il codice va tenuto altrove.

### Formato delle correzioni, versione 1

File `<nome>-correzioni-AAAAMMGG-HHMMSS.scbc`. Stesse chiavi, stessa cifratura e stesso MAC del [diario](m3-privacy.md#formato-versione-1), con altri
prefissi: una riga di un tipo non è mai valida per l'altro. Il file `.scbb` è [un'altra cosa](scbb-file.md): contiene diario, correzioni ed energia.

```text
SCBB-CORREZIONI;1;<nome del diario>
C1;<numero>;<testo sigillato>;<MAC>
```

| Testo della riga | Significato |
|---|---|
| `C1;<numero>;<ora UTC>;RD;r=…[;l=…][;c=…][;k=…][;f=…]` | come la riga [`RD`](m3-trip-diary.md#righe-del-diario) del diario |
| `C1;<numero>;<ora UTC>;FI` | ultima riga: se manca, il file è stato tagliato |

Le correzioni si applicano **dopo** tutto il diario, in ordine di ora: campo per campo vale l'ultima. L'ora cresce sempre, anche se l'orologio del
telefono torna indietro. Una correzione per un rifornimento assente si conserva e si segnala.
`Keys.open(riga, "C1", "C1")` di `tools/diary_reference.py` le apre senza usare l'app.

## Esportazioni

**Non sono cifrate:** chi le riceve vede luoghi, orari e spese. È una scelta di chi le crea, un file alla volta.

| File | Contenuto |
|---|---|
| CSV energia; CSV cariche e scariche | una riga per tratto, o per sessione: [campi](energy-log-format.md) |
| CSV rifornimenti; CSV viaggi e soste | separatore `;` e virgola decimale, per Excel in italiano; ore italiane e UTC |
| GPX | partenze, soste, arrivi e rifornimenti. Le linee uniscono i punti: **non sono la strada percorsa**, che il diario non contiene |
| JSON | tutto, compresi il testo originale di ogni riga e le correzioni |

## Privacy

- La pagina si vieta da sola ogni invio: la sua regola di sicurezza (CSP `connect-src 'none'`) la fa rispettare il browser. Nessuna mappa, perché
  chiederebbe a un server esterno le zone visitate.
- Codice, chiavi e diario aperto stanno solo in memoria: niente cookie, memoria del browser o log. Il codice sparisce dalla pagina
  appena il diario si apre. "Chiudi diario" ricarica la pagina.
- L'uso senza rete conserva una copia dell'**app**, non dei dati.
- Chi pubblica la pagina, o chi controlla l'account che la ospita, potrebbe cambiarla in una che ruba il codice. Vale per ogni app web. Per
  evitarlo si usa il file aperto dal PC.

Che cosa l'app **non** può garantire:

- JavaScript non assicura la cancellazione della memoria. Su un dispositivo infetto, o con estensioni del browser invadenti, il codice è a
  rischio: meglio una finestra senza estensioni.
- Le tastiere di terze parti e gli appunti possono conservare le parole. La foto del QR evita di scriverle.
- La foto del QR resta nella galleria e nei suoi backup: vedi [dove tenere il codice](m3-privacy.md#tenerlo-in-un-cloud-personale).

## Se qualcosa non torna

| Messaggio | Significato |
|---|---|
| Codice sbagliato / parola non nell'elenco | una parola è diversa o fuori posto. Il controllo ne lascia passare 1 su 16: in quel caso compare il messaggio successivo |
| Il codice è di un altro diario | file e codice non corrispondono |
| Righe rovinate o estranee | saltate; tutte le altre si leggono |
| Righe mancanti | numeri assenti nel mezzo. **Se mancano le ultime, l'app non può saperlo** |
| Non trovo il QR | ritaglia la foto attorno al QR, o scrivi le parole |

## Limiti di questa versione

- Non trasforma una sosta passata in rifornimento e non aggiunge note.
- Non si può svuotare un dato già inserito, solo sostituirlo.
- Il QR si legge da una foto, non dal vivo.
- Le correzioni non salvate si perdono se il telefono chiude l'app: niente viene conservato di nascosto.
- Viaggi e soste vengono interpretati con le regole di [M3](m3-trip-diary.md#come-si-ricostruisce-il-diario), mai provate su strada.

## Prove automatiche

`app/test/test_app.py` usa un browser vero e diari creati da PyNaCl, non dal codice dell'app: vettore pubblicato, ogni byte di una riga cambiato e
ogni taglio possibile, righe mancanti, estranee, doppie e in disordine, codice sbagliato, file di altro tipo, completamento e riapertura, esportazioni,
file con la foto del QR, anche storta e sfocata, uso senza rete, nessuna richiesta di rete, nessun dato lasciato nel browser. Il file di correzioni viene riaperto con il
riferimento in Python. La CI le ripete con Chromium, Firefox, WebKit (il motore di Safari) ed Edge.

```powershell
python -m venv ..\venv-app
..\venv-app\Scripts\python -m pip install --only-binary :all: -r app\test\requirements.txt
..\venv-app\Scripts\python app\test\test_app.py
```

## Da verificare

- [ ] Un diario di prova scritto dal M5Stack si apre sul PC: stesse righe di `tools/diary_reference.py`.
- [ ] iPhone, dalla rete di casa: QR da una foto della galleria, scelta del file, download delle correzioni, riapertura.
- [ ] iPhone, da https: salvataggio con il foglio di condivisione.
- [ ] iPhone: icona nella schermata Home e apertura in modalità aereo, dopo la pubblicazione.
- [ ] Android: `index.html` aperto dall'app File, scelta del file e scaricamento.
- [ ] CSV in Excel e GPX in un'app di mappe.
- [ ] Un viaggio vero corrisponde al ricordo.

## Licenze

App: GPL-3.0-or-later. Contiene libsodium.js (ISC) e jsQR (Apache-2.0), compatibili: versioni, impronte e sorgenti in
[app/vendor](../app/vendor/README.md). I testi completi sono anche in fondo alla pagina dell'app.
