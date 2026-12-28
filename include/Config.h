// Configurazione di SCBB. Ogni valore si puo' sovrascrivere da platformio.ini,
// ad esempio: -DBMS_NAME='"ALTRO_NOME"'
#pragma once
#include <stdint.h>

// Nome Bluetooth osservato da Emanuele. Il confronto e' esatto, a parte
// maiuscole/minuscole e spazi iniziali o finali.
#ifndef BMS_NAME
#define BMS_NAME "DP04S007L4S200A"
#endif

// 0 = si collega solo al nome configurato.
// 1 = in mancanza del nome accetta qualunque dispositivo che annuncia FF00.
// Tenere 0 in campeggio: potrebbe essere la batteria del vicino.
#ifndef BMS_ALLOW_SERVICE_ONLY
#define BMS_ALLOW_SERVICE_ONLY 0
#endif

// 1 = scrive nel log i nomi di tutti i dispositivi Bluetooth vicini. Serve solo
// se il BMS non viene trovato. Il log conterra' nomi di estranei: non pubblicarlo.
#ifndef SCBB_LOG_ALL_NAMES
#define SCBB_LOG_ALL_NAMES 0
#endif

#ifndef SCBB_VERSION
#define SCBB_VERSION "M4+Victron"
#endif

// 1 = banco di prova: pulsanti e copia dello schermo dal cavo USB, chiavi in uno
// spazio separato. Si usa solo con annunci inventati, mai nel camper.
#ifndef SCBB_VICTRON_BANCO
#define SCBB_VICTRON_BANCO 0
#endif

// GPIO del M5Stack su cui arriva la trasmissione del modulo GPS.
// -1 = GPS spento: il pin dipende dal modulo e va verificato prima.
#ifndef SCBB_GPS_RX_PIN
#define SCBB_GPS_RX_PIN -1
#endif

namespace config {
constexpr uint32_t kScanMs = 4000;             // durata di una scansione
constexpr uint32_t kConnectTimeoutMs = 5000;   // per singolo tentativo
constexpr uint32_t kBasicPeriodMs = 1500;      // richiesta 0x03
constexpr uint32_t kCellsPeriodMs = 3000;      // richiesta 0x04
constexpr uint32_t kResponseTimeoutMs = 1000;  // attesa di una risposta
constexpr uint32_t kDataTimeoutMs = 10000;     // senza dati validi: riconnette
constexpr uint32_t kStaleMs = 5000;            // oltre, i valori diventano grigi
constexpr int32_t kIdleCurrentMa = 100;        // sotto 0,1 A: "FERMO"
constexpr uint32_t kUiPeriodMs = 250;
constexpr uint32_t kNoticePeriodMs = 2500;  // rotazione degli avvisi
constexpr uint8_t kBrightness[] = {200, 70, 12};  // giorno, sera, notte
constexpr uint32_t kEditTimeoutMs = 30000;  // inserimento abbandonato
constexpr uint32_t kHoldMs = 1000;          // pressione lunga
constexpr uint32_t kQuestionGuardMs = 1000;  // domanda appena apparsa: il tasto era per la pagina di prima
// microSD del Core Basic, sullo stesso bus SPI del display (documentazione M5Stack).
constexpr uint8_t kSdCsPin = 4;
constexpr uint32_t kSdHz = 10000000;
// Ascolto degli annunci Victron: 30 ms ogni 100, il resto della radio e' del BMS.
constexpr uint16_t kVictronIntervalMs = 100;
constexpr uint16_t kVictronWindowMs = 30;
constexpr uint32_t kVictronRestartMs = 2000;  // fra due tentativi di avvio
constexpr uint32_t kVictronSettleMs = 3000;   // appena collegato al BMS, prima si leggono i suoi dati
constexpr uint32_t kVictronLogMs = 30000;
}  // namespace config
