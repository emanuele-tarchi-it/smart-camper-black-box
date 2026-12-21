// Logica di collegamento senza hardware: scelta del BMS, ritmo delle
// richieste, attese di riconnessione, freno ai log. Il tempo arriva sempre
// da fuori, in millisecondi, e puo' ricominciare da zero (49 giorni).
#pragma once
#include <stdint.h>

#include "JbdProtocol.h"

enum class DeviceMatch : uint8_t { None, ServiceOnly, Name };

// name puo' essere vuoto. Con wantedName vuoto conta solo il servizio FF00.
DeviceMatch matchDevice(const char* name, bool advertisesFf00, const char* wantedName);

class PollScheduler {
 public:
  enum class Action : uint8_t { None, SendBasic, SendCells, LinkTimeout };
  struct Timing {
    uint32_t basicPeriodMs;
    uint32_t cellsPeriodMs;
    uint32_t responseTimeoutMs;
    uint32_t dataTimeoutMs;
  };
  explicit PollScheduler(const Timing& timing) : timing_(timing) { begin(0); }

  void begin(uint32_t nowMs);
  // Una sola richiesta in volo alla volta. Le celle non bloccano mai i dati
  // principali: solo la mancanza di 0x03 fa cadere il collegamento.
  Action next(uint32_t nowMs);
  void onResponse(jbd::Request request, uint32_t nowMs);
  uint32_t missedResponses() const { return missed_; }

 private:
  Timing timing_;
  bool waiting_;
  jbd::Request waitingFor_;
  uint32_t sentMs_;
  bool basicSent_;
  uint32_t basicSentMs_;
  uint32_t lastBasicOkMs_;
  bool cellsSent_;
  uint32_t cellsSentMs_;
  bool cellsAllowed_;
  uint32_t missed_;
};

class Backoff {
 public:
  Backoff() : step_(0) {}
  uint32_t nextMs();  // 2, 4, 8, 15, 15... secondi
  void reset() { step_ = 0; }

 private:
  uint8_t step_;
};

// Lascia passare i primi `burst` messaggi, poi uno ogni `periodMs`.
class LogThrottle {
 public:
  LogThrottle(uint16_t burst, uint32_t periodMs)
      : burst_(burst), periodMs_(periodMs), passed_(0), lastMs_(0), suppressed_(0) {}
  bool allow(uint32_t nowMs);
  uint32_t takeSuppressed();
  void reset() { passed_ = 0; suppressed_ = 0; }

 private:
  uint16_t burst_;
  uint32_t periodMs_;
  uint16_t passed_;
  uint32_t lastMs_;
  uint32_t suppressed_;
};
