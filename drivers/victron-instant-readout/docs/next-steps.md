# Prossimi passi

Proposte. L'ordine generale dei driver è già deciso da Emanuele: JBD, Victron Instant Readout, VE.Direct, altri BMS con tester
reali.

**28 dicembre 2026:** la ricezione su ESP32 (V2) è scritta, prima della prova V1. La prova con apparecchi veri si fa quindi direttamente sul
M5Stack: [victron.md](../../../docs/victron.md). La tabella resta come motivazione delle scelte.

| Milestone | Pro | Contro | Rischi |
|---|---|---|---|
| **V1. Prova con annunci reali**: parti A e B della [prova](hardware-test.md), solo telefono e Mac | circa un'ora, nessun firmware nuovo; dice subito se il decoder è giusto | non produce ancora una funzione per chi guida | annunci più rari del previsto |
| **V2. Ricezione su ESP32 e modello comune con JBD**: programma di prova separato, che ascolta Victron mentre legge il BMS | verifica la convivenza dei due Bluetooth, il punto tecnico più incerto | va decisa la custodia della chiave | la ricerca continua può disturbare il collegamento al BMS; memoria limitata |
| **V3. VE.Direct cablato** per lo shunt | valori completi, niente chiave, protocollo ufficiale; funziona con shunt senza Bluetooth | cavo e una porta seriale, forse in conflitto col GPS | livelli elettrici diversi tra dispositivi: un collegamento sbagliato può danneggiare l'M5Stack; serve isolamento da valutare |

**Raccomandazione:** V1 appena finita M1, perché costa poco e può smentire tutto il resto. Poi V2: lo SmartShunt 300 A di Emanuele ha
il Bluetooth, quindi l'ordine deciso resta valido. V3 può aspettare e servirà soprattutto a chi ha uno shunt senza Bluetooth.
L'Orion-Tr Smart resta leggibile solo via Bluetooth. La scelta è di Emanuele.

L'app Android può diventare un'alternativa a V2: ha già il Keystore e il Bluetooth. Va decisa dopo la prova della PR n. 9.
