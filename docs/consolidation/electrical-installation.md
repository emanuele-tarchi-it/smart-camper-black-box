# Installazione elettrica

**Bozza, mai provata.** Non sostituisce un installatore. Una batteria al litio da 320 Ah può fondere un attrezzo o incendiare un cavo: se
non hai esperienza, il collegamento a 12 V lo fa un professionista.

> **Per la prova M1 non serve nulla di tutto questo.** Il M5Stack si alimenta dalla porta USB del Mac. Nessun cavo verso la batteria.

## Che cosa sappiamo

| Dato | Valore | Origine |
|---|---|---|
| Ingresso del Core Basic | 5 V, 500 mA | [M5Stack](https://docs.m5stack.com/en/core/basic) |
| Batteria interna | 110 mAh; 150 nelle versioni fino al 2020 | M5Stack |
| Temperatura d'uso | 0-60 °C | [documentazione presso un distributore](https://docs.m5stack.switch-science.com/en/core/basic), da confermare per la tua versione |
| Consumo con SCBB | **mai misurato** | |
| Tensioni del camper con alternatore, avviamento, disturbi | **mai misurate** | |

## Checklist

### Collegamento a 12 V

- [ ] Prelievo da un punto **già protetto** della centralina servizi, non dai poli della batteria.
- [ ] **Fusibile sul positivo, il più vicino possibile al prelievo.** Protegge il cavo: il suo valore sta sotto la portata del cavo e
      sopra la corrente massima del convertitore.
- [ ] Se il prelievo è vicino alla batteria, fusibile e portafusibile con **potere di interruzione** adatto al litio. Un comune fusibile a
      lama può non bastare: chiedi all'installatore.
- [ ] Negativo sul negativo servizi, **dopo** lo shunt, così il consumo viene contato.
- [ ] Cavo per uso automobilistico, sezione scelta su corrente e lunghezza; polarità controllata con il tester **prima** di collegare.
- [ ] Interruttore raggiungibile.

### Convertitore 12 → 5 V

- [ ] Dichiarato per veicoli, con ingresso ben oltre la tensione di ricarica e protezione da sovratensioni, inversione e corto circuito.
- [ ] Uscita 5 V stabile, almeno 1 A. Misurata a vuoto e con il M5Stack acceso, **prima** di collegarlo.
- [ ] Consumo a vuoto dichiarato: conta tutto il giorno.
- [ ] Mai due alimentazioni insieme: prima di collegare il Mac, togli i 12 V, salvo che il circuito lo preveda.

### Calore

- [ ] Non sul cruscotto, non al sole, non vicino a stufa, inverter o frigo.
- [ ] Aria intorno a M5Stack e convertitore. Dopo un'ora, nulla deve scottare.
- [ ] Il M5Stack contiene una batteria al litio: se si gonfia, si deforma o scalda, **scollega e non riusarlo**.
- [ ] D'estate, a camper chiuso, misurare la temperatura nel punto scelto. Se supera i limiti, spegnere o spostare.

### Vibrazioni

- [ ] Dispositivo e convertitore fissati; nessun peso sul connettore USB.
- [ ] Cavi bloccati vicino ai connettori, passacavo dove attraversano la lamiera.
- [ ] microSD in sede dopo un tratto sconnesso.
- [ ] Non copre strumenti, airbag, pedali, uscite. Non si usa guidando.

### Accensione e spegnimento

- [ ] Togliendo i 12 V continua per poco con la batteria interna: quanto?
- [ ] Tornando i 12 V riparte da solo?
- [ ] All'avviamento del motore si riavvia? Cercare nel log righe `AVVIO` ripetute.
- [ ] Spento durante un salvataggio, il diario si rilegge.
- [ ] Il collegamento Bluetooth continuo impedisce al BMS di riposare? Confrontare il consumo con e senza.

## Misurare il consumo

1. Tester in serie sul positivo **a valle del fusibile**, sulla portata giusta. Mai in parallelo alla batteria.
2. Annota corrente con schermo al massimo, al minimo, BMS collegato, in ricerca, con GPS e con microSD.
3. Misura anche il **solo convertitore**.
4. Poi 24 ore continue, leggendo gli Ah dallo shunt con tutto il resto spento.

| Situazione | mA a 12 V | Ah al giorno |
|---|---|---|
| Solo convertitore | | |
| Schermo minimo, BMS collegato | | |
| Schermo massimo | | |
| BMS non trovato, in ricerca | | |
| 24 ore reali | | |

**Ah al giorno = mA × 24 ÷ 1000.** Esempi **calcolati, non misurati**, a 13,2 V e con un convertitore all'85%:

| Assorbimento a 5 V, ipotetico | A 12 V | Al giorno | Su 320 Ah |
|---|---|---|---|
| 200 mA | 89 mA | 2,1 Ah | 0,7% |
| 500 mA, il massimo dichiarato | 223 mA | 5,3 Ah | 1,7% |

Con 320 Ah è poco per un fine settimana. In rimessaggio, senza ricarica, un mese al massimo dichiarato porterebbe via metà batteria: per le
soste lunghe va **spento dall'interruttore**.

## Superata quando

- [ ] tutte le voci sopra sono verificate, con foto **senza** etichette o numeri di serie;
- [ ] 24 ore accesi, nessun riavvio, consumo scritto;
- [ ] tre avviamenti del motore senza riavvii;
- [ ] nessuna parte troppo calda;
- [ ] Emanuele ha deciso se il consumo è accettabile.

Corrisponde al gate **G3** della roadmap e serve prima dei tester esterni: nessuno deve ricevere istruzioni elettriche non provate.
