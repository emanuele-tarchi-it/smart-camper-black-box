# File `.scbb`, versione 0.1: copia completa e cifrata

**Stato, 28 dicembre 2026: scritto e letto dall'app web e dall'app Android, con diari inventati. Versione instabile: può ancora cambiare.**

Un solo file da conservare o passare da un dispositivo all'altro, al posto di diario, correzioni e registro energia separati. Realizza la parte
cifrata della proposta `.scbb` della visione; le parti in chiaro (`diary.jsonl`, tracciati, foto) **non ci sono ancora**.

- È uno ZIP: rinominandolo `.zip` si apre ovunque. Dentro, i file del M5Stack e dell'app sono **identici**, byte per byte, e **ancora cifrati**.
- Lo apre solo il [codice di recupero](m3-privacy.md#il-codice-di-recupero). Il codice non è mai nel file. **Non tenerli insieme.**
- Chi ha il file senza il codice vede il nome del diario, quando è stato creato il file, quante righe ci sono e quanto pesano.

```text
f3894d01-copia-20261228-101500.scbb
├── manifest.json
├── LEGGIMI.txt
└── vault/
    ├── f3894d01.dia                 obbligatorio, uno solo
    ├── f3894d01-correzioni.scbc     solo se ci sono correzioni
    └── f3894d01-001.ene             registro energia, zero o più
```

```json
{
  "format": "scbb",
  "version": "0.1.0",
  "created": 1800000000,
  "generator": {"name": "scbb-web", "version": "1"},
  "diary": "f3894d01",
  "files": [
    {"path": "vault/f3894d01.dia", "type": "diary", "privacy": "encrypted", "bytes": 3084, "sha256": "…"}
  ],
  "extensions": []
}
```

`type`: `diary`, `fixes`, `energy`. `created` in secondi UTC.

## Chi scrive

- ZIP senza compressione, così un punto rovinato rovina poche righe; nomi ASCII, niente ZIP64 né password. `manifest.json` per primo.
- Conserva i file che non conosce, elencandoli nel nuovo manifest con lo stesso `type`.
- Rilegge il file prima di consegnarlo.

## Chi legge

1. Usa l'indice finale dello ZIP. Accetta anche la compressione normale (metodo 8), nel caso qualcuno l'abbia rifatto con un altro programma.
2. **Rifiuta tutto** se: manca o non si capisce il manifest, `version` non comincia con `0.1.`, un nome è doppio o non sicuro (assoluto, con
   `..`, `\` o caratteri diversi da lettere, cifre, `.`, `_`, `-`, `/`), ci sono più di 1000 voci o più di 100 MB in tutto, non c'è esattamente un `diary`.
3. Un file elencato ma assente, o con impronta diversa: avvisa. Se è rovinato ma leggibile lo usa lo stesso, perché ogni riga ha il suo MAC.
4. File non elencati nel manifest: li ignora.
5. L'impronta trova gli errori, **non** le modifiche volute. Quelle le trova il MAC di ogni riga, come nei file sciolti.

## Correzioni

Il [formato `.scbc`](m5-app.md#formato-delle-correzioni-versione-1) non cambia. Regola aggiunta, uguale nelle due app: due correzioni con la **stessa ora** si
applicano in ordine alfabetico del testo. Prima dipendeva dall'ordine di apertura dei file, e due telefoni potevano mostrare valori diversi.

## Prove incrociate

In `docs/scbb-vectors` ci sono file inventati scritti dalle due app, con il [codice pubblico](m3-privacy.md#vettore-di-prova). Ogni app apre quello dell'altra nei
test automatici e deve trovare le stesse correzioni e gli stessi totali.
