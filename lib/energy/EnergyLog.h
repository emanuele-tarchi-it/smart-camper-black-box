// Registro energia sulla microSD: file proprio, cifrato con le chiavi del diario
// e, come il diario, mai rileggibile dal M5Stack. Formato: docs/energy-log-format.md
#pragma once
#include <stddef.h>

#include "DiaryCrypto.h"
#include "EnergyMeter.h"

class EnergyFiles {
 public:
  virtual ~EnergyFiles() {}
  virtual bool size(const char* name, uint32_t& bytes) = 0;  // un file che manca misura 0
  virtual bool read(const char* name, uint32_t offset, char* out, size_t length) = 0;
  virtual bool append(const char* name, const char* data, size_t length) = 0;
};

enum class EnergyLogState : uint8_t {
  Off,      // diario non attivo, o che non registra
  Ready,
  Damaged,  // nessuna riga valida in fondo al file: non si scrive a caso
  Failed    // l'ultima scrittura non e' riuscita; si riprova alla prossima
};

// Riga prima della cifratura. Restituisce la lunghezza, 0 se non ci sta.
size_t energyLine(char* out, size_t size, uint32_t number, uint32_t boot, uint32_t utcSeconds, const EnergySample& sample);

class EnergyLog {
 public:
  static const uint32_t kMaxFile = 4u * 1024 * 1024;  // poi se ne inizia un altro
  static const uint32_t kMaxTail = 64 * 1024;         // quanto si cerca indietro l'ultima riga valida

  explicit EnergyLog(EnergyFiles& files);
  // keys = nullptr sospende. Le stesse chiavi non fanno rileggere il file.
  void use(const WriteKeys* keys);
  EnergyLogState state() const { return state_; }
  uint32_t saved() const { return saved_; }  // righe scritte dall'accensione
  uint32_t lost() const { return lost_; }

  // utcSeconds: l'ora di adesso, 0 se ignota. false = non salvato.
  bool write(const EnergySample& sample, uint64_t uptimeMs, uint32_t utcSeconds);

 private:
  void name(char (&out)[32], uint16_t index) const;
  bool findEnd();
  bool lastNumber(const char* file, uint32_t size, uint32_t& number);

  EnergyFiles& files_;
  EnergyLogState state_;
  WriteKeys keys_;
  bool known_;  // file e numero gia' trovati per queste chiavi
  uint16_t index_;
  uint32_t size_, next_, boot_, saved_, lost_;
  bool tailDirty_;
};
