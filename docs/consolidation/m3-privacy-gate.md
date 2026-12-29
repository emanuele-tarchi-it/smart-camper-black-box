# Privacy gate di M3

> **Fotografia del 22 dicembre 2026, superata.** M3 è stata unita solo dopo aver reso il diario sempre cifrato: [m3-privacy.md](../m3-privacy.md). È più dell'opzione A scelta qui. Stato di oggi: [roadmap](../roadmap.md).


**Deciso da Emanuele il 22 dicembre 2026, non ancora realizzato:** opzione A, prima di unire M3. Il codice si tocca solo dopo la prova
M1. I dettagli tecnici sotto restano una proposta.

## Il problema

Con GPS e microSD attivi, M3 scrive su `/scbb/diario.txt` **posizioni e orari in chiaro**. Chi trova la scheda sa dove dormi e quando sei
via. Questo contrasta con la decisione già presa: dati sensibili cifrati di norma, in chiaro solo per scelta esplicita.

**Quanto è grave oggi:**

| Situazione | Posizioni scritte? |
|---|---|
| Firmware standard: GPS non configurato | **no** |
| Firmware `m5stack-core-gps` con microSD | **sì, sempre e senza chiedere** |
| App Android | cifrate di norma |

Nessuno lo sta usando. Il momento giusto per correggere è adesso, prima che entri in `main`.

## Opzioni

| Opzione | Pro | Contro e rischi |
|---|---|---|
| **A. Non salvare le posizioni di norma.** Restano ora, chilometri, durata e rifornimenti. Chi vuole le attiva, con avviso | piccola; un solo punto del codice crea il dato; diario ancora utile | si perde "dove"; **gli orari restano in chiaro** e dicono comunque quando sei via |
| B. Diario spento se c'è il GPS | nessun dato esposto | si perde tutta M3 |
| C. Aspettare il vault cifrato | soluzione definitiva | da progettare e provare sull'ESP32; blocca la pila e i documenti |
| D. Unire così, con l'avviso | nessun lavoro | contraddice una decisione presa; un avviso non protegge |

**Deciso [E]: A**, prima di unire M3. **Proposta [P]:** C più avanti. A non sostituisce la cifratura: riduce il danno finché non c'è.

## Che cosa cambierebbe con A

- Un'impostazione unica, spenta di norma. Nel codice la posizione entra nel diario in una sola funzione, `currentMoment()`.
- Chi la attiva legge: *"Le posizioni saranno scritte in chiaro sulla scheda. Chi la trova vede dove sei stato."*
- Il display mostra sempre se le posizioni vengono salvate.
- Una scheda che contiene già posizioni viene segnalata. Il firmware **non** la cancella da solo.
- Il GPS continua a servire per ora, chilometri e soste. La posizione attuale resta sullo schermo, non su file.
- La futura ricerca dei distributori usa la posizione del momento: non richiede di salvarla.

**Attivazione:** con un'opzione di compilazione è minima, ma solo chi compila può scegliere. Con una voce di menu è più giusta e richiede
più codice. **Proposta:** compilazione con il gate, menu insieme al vault.

## Il gate è superato quando

- [ ] un viaggio sintetico completo, con viaggio, sosta, rifornimento e sosta convertita, produce un file **senza alcuna posizione**;
- [ ] lo stesso viaggio, con l'opzione attiva, le contiene: il test sa riconoscerle;
- [ ] diari già scritti, con e senza posizioni, si leggono ancora;
- [ ] il log seriale continua a non contenerne;
- [ ] la CI prova entrambi i firmware, con e senza GPS;
- [ ] documenti e avvisi dicono anche che **gli orari restano leggibili**;
- [ ] su hardware: scheda letta al computer dopo un giro, nessuna posizione.

I primi sei bastano per unire la PR n. 6. L'ultimo serve per usarla in viaggio.

## Che cosa resta scoperto

Orari in chiaro, posizione sullo schermo, schede già scritte, cancellazione non garantita sulle memorie flash. Si chiudono solo con il
vault e con dati cifrati dall'inizio.
