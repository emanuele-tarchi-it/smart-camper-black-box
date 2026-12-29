# Schermate

Disegni in testo con **dati inventati**. Le immagini vere, prese dagli emulatori, sono negli artifact `schermate-android-28` e
`schermate-android-35` di ogni CI.

```text
┌ SCBB Mobile ──────── Privacy ┐  ┌ Batteria ─────────── Privacy ┐
│        [logo camper]         │  │ Stato          BMS collegato │
│ BMS            BMS collegato │  │ Sola lettura                 │
│ Batteria                 87% │  │ 87%                          │
│ GPS               GPS attivo │  │ ████████████████████░░░      │
│ Viaggio               0,5 km │  │ Capacità     278,4 di 320 Ah │
│ [       Vedi batteria      ] │  │ In uso                 164 W │
│ [       Ferma viaggio      ] │  │ Corrente            -12,34 A │
│ [   Ho fatto rifornimento  ] │  │ Tensione             13,28 V │
│ [       Esporta .scbb      ] │  │ Celle: min 3318  max 3330 mV │
├──────────────────────────────┤  │ Differenza             12 mV │
│ Stato Batteria Viaggio  ...  │  │ [      Scollega BMS        ] │
└──────────────────────────────┘  └──────────────────────────────┘

┌ Viaggio ──────────── Privacy ┐  ┌ Carburante ───────── Privacy ┐
│ 0,5 km                       │  │ [   Ho fatto rifornimento  ] │
│ GPS               GPS attivo │  │ Da completare                │
│ Precisione               5 m │  │  22/12/2026 06:24            │
│ Velocità             72 km/h │  │  Km stimati           50.000 │
│ [       Ferma viaggio      ] │  │  Litri                    -- │
│ Chilometri del camper        │  │  Costo                    -- │
│ Stima              50.000 km │  │  Completa                    │
│ [         Correggi         ] │  │                              │
└──────────────────────────────┘  └──────────────────────────────┘

┌ Diario ───────────── Privacy ┐  ┌ Privacy ─────────────────────┐
│ Esporta .scbb                │  │ Nessun account, nessuna rete │
│  (•) Cifrato (consigliato)   │  │ Dove ti fermi:               │
│  ( ) Senza dati sensibili    │  │  (•) Cifrato (consigliato)   │
│  ( ) Tutto in chiaro         │  │  ( ) Non salvare coordinate  │
│  Passphrase  [............]  │  │  ( ) In chiaro               │
│ [         Esporta          ] │  │ Permessi: a che cosa servono │
│ Apri un file .scbb           │  │ [      Copia il log        ] │
│ Diario: viaggi, soste, note  │  │ [  Cancella tutti i dati   ] │
└──────────────────────────────┘  └──────────────────────────────┘
```

Stati da riconoscere: **Dati vecchi** (valori grigi e avviso dopo 5 secondi), **Riprovo tra poco**, **viaggio interrotto**
(l'app chiede se riprendere o terminare).
