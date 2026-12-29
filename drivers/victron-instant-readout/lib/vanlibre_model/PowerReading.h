// Modello dati comune VanLibre per batterie e caricatori, di qualunque marca.
// Spiegazione e corrispondenze: docs/data-model.md
#pragma once
#include <stdint.h>

namespace vanlibre {

// Da dove viene un singolo valore. Un valore sconosciuto non e' mai zero.
enum class Origin : uint8_t {
  Unknown,     // il dispositivo non lo trasmette o lo dichiara non disponibile
  Measured,    // misurato dal dispositivo
  Estimated,   // stimato dal dispositivo, per esempio il SOC
  Calculated   // calcolato da VanLibre a partire da valori misurati
};

struct Value {
  int32_t amount;
  Origin origin;
  bool known() const { return origin != Origin::Unknown; }
};

enum class SourceKind : uint8_t { Unknown, BatteryMonitor, DcDcCharger, SolarCharger, AcCharger };
enum class Protocol : uint8_t { Unknown, JbdBle, VictronInstantReadout, VeDirect };

// Quanto ci si puo' fidare della decodifica, non del dispositivo.
enum class Confidence : uint8_t {
  None,
  Provisional,        // il produttore dichiara il formato ancora provvisorio
  Documented,         // formato documentato dal produttore, non provato da noi
  VerifiedOnHardware  // confrontato con un dispositivo reale: oggi nessuno
};

enum class ChargeStage : uint8_t {
  Unknown, Off, LowPower, Fault, Bulk, Absorption, Float, Storage, Equalize,
  Inverting, PowerSupply, Starting, Recondition, BatterySafe, ExternalControl
};

struct PowerReading {
  SourceKind kind;
  Protocol protocol;
  Confidence confidence;
  uint32_t receivedMs;     // orologio monotono di chi riceve

  // Lato batteria. Corrente e potenza positive = energia che ENTRA in batteria.
  Value voltageMv;
  Value currentMa;
  Value powerMw;
  Value socPermille;
  Value consumedMah;
  Value remainingMinutes;
  Value temperatureDeciC;

  // Altri ingressi e uscite.
  Value inputVoltageMv;    // DC-DC: lato alternatore
  Value inputPowerMw;      // solare: potenza dei pannelli
  Value loadCurrentMa;     // solare: uscita carichi
  Value yieldTodayWh;      // solare: energia di oggi
  Value starterVoltageMv;
  Value midpointVoltageMv;

  // Stato. I codici del produttore si conservano cosi' come arrivano.
  bool stageReported;
  ChargeStage stage;       // Unknown anche per un codice che non conosciamo
  uint8_t stageCode;
  bool errorReported;
  uint8_t errorCode;       // 0 = nessun errore
  bool alarmReported;
  uint16_t alarmBits;
  bool offReasonReported;
  uint32_t offReasonBits;

  uint32_t ageMs(uint32_t nowMs) const { return nowMs - receivedMs; }
};

}  // namespace vanlibre
