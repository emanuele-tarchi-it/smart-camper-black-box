# Prossimi passi

Proposte. L'ordine generale dei driver è già deciso da Emanuele: JBD, Victron Instant Readout, VE.Direct, altri BMS con tester
reali. **Nulla qui parte prima della prova M1.**

| Milestone | Pro | Contro | Rischi |
|---|---|---|---|
| **V1. Prova con annunci reali**: parti A e B della [prova](hardware-test.md), solo telefono e Mac | circa un'ora, nessun firmware nuovo; dice subito se il decoder è giusto | non produce ancora una funzione per chi guida | shunt senza Bluetooth; annunci più rari del previsto |
| **V2. Ricezione su ESP32 e modello comune con JBD**: programma di prova separato, che ascolta Victron mentre legge il BMS | verifica la convivenza dei due Bluetooth, il punto tecnico più incerto | va decisa la custodia della chiave | la ricerca continua può disturbare il collegamento al BMS; memoria limitata |
| **V3. VE.Direct cablato** per lo shunt | valori completi, niente chiave, protocollo ufficiale; funziona con shunt senza Bluetooth | cavo e una porta seriale, forse in conflitto col GPS | livelli elettrici diversi tra dispositivi: un collegamento sbagliato può danneggiare l'M5Stack; serve isolamento da valutare |

**Raccomandazione:** V1 appena finita M1, perché costa poco e può smentire tutto il resto. Poi V2 se lo shunt ha il Bluetooth; se
non ce l'ha, V3 passa avanti. L'Orion-Tr Smart resta comunque leggibile solo via Bluetooth. La scelta è di Emanuele.

L'app Android può diventare un'alternativa a V2: ha già il Keystore e il Bluetooth. Va decisa dopo la prova della PR n. 9.
