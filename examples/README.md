# Esempi

**Tutti i dati in questa cartella sono inventati.** Nessun viaggio, camper, batteria o luogo reale. Le coordinate sono in mezzo
all'oceano, vicino a 0 N 0 E.

| Cartella | Contenuto |
|---|---|
| [synthetic-bms-frames](synthetic-bms-frames/) | risposte JBD con i valori attesi |
| [synthetic-gps-tracks](synthetic-gps-tracks/) | frasi NMEA |
| [sample-scbb-file](sample-scbb-file/) | un file `.scbb`, aperto in una cartella |

`python3 tools/check_examples.py` ricontrolla impronte, checksum e che le posizioni restino nell'oceano. Gira anche in CI.

Non aggiungere dati reali, nemmeno "ripuliti": quelli del BMS vero, una volta controllati, andranno nei test, con la loro
provenienza dichiarata.
