// Custodia del diario: cifra cio' che viene annotato e decide se si puo' registrare.
// Non sa decifrare. Non conosce ne' la microSD ne' la memoria del M5Stack, che
// stanno dietro due interfacce: nei test sono finte.
#pragma once
#include "DiaryCrypto.h"
#include "DiaryWriter.h"

class CardStore {
 public:
  virtual ~CardStore() {}
  virtual bool mount() = 0;
  virtual bool mounted() const = 0;
  virtual bool exists(const char* name) = 0;
  // Aggiunge in fondo, creando il file se manca. false = non garantito.
  virtual bool append(const char* name, const char* data, size_t length) = 0;
  virtual bool open(const char* name) = 0;
  virtual int read(char* data, size_t size) = 0;  // 0 = fine, -1 = errore
  virtual void close() = 0;
  virtual bool remove(const char* name) = 0;
};

class KeyStore {
 public:
  enum class Status : uint8_t { Missing, Found, Error };
  virtual ~KeyStore() {}
  virtual Status load(uint8_t (&bytes)[kWriteKeysSize]) = 0;
  virtual bool save(const uint8_t (&bytes)[kWriteKeysSize]) = 0;
  // Ultimo numero di riga scritto: rivela un file accorciato o sostituito.
  virtual uint32_t lastNumber() = 0;
  virtual bool saveLastNumber(uint32_t number) = 0;
  // Numero dell'ultimo rifornimento da completare, 0 = nessuno. Solo il numero:
  // niente ora, posizione o chilometri.
  virtual uint32_t pendingRefuel() = 0;
  virtual bool savePendingRefuel(uint32_t number) = 0;
};

enum class VaultState : uint8_t {
  NotConfigured,  // il proprietario non ha ancora scelto: non si registra nulla
  KeyError,       // chiavi illeggibili: non si registra
  NoCard,         // microSD assente o illeggibile
  FileMissing,    // la microSD non contiene questo diario
  FileShortened,  // mancano le ultime righe
  Recording
};

// Passaggi dell'attivazione, in ordine. Il numero compare sul display ("E4") e nel log.
enum class ActivationStep : uint8_t {
  None = 0,
  Crypto = 1,         // libsodium
  Mount = 2,          // microSD
  Create = 3,         // file con la sua prima riga
  ReadBack = 4,       // la prima riga, riletta, e' quella scritta
  LastNumber = 5,     // memoria interna: ultimo numero di riga
  PendingRefuel = 6,  // memoria interna: rifornimento da completare
  Keys = 7,           // memoria interna: chiavi per scrivere
  Cleanup = 8         // solo dopo un errore: toglie il file incompleto
};

class Vault : public DiarySink {
 public:
  // Riceve l'esito di ogni passaggio, per il log. Mai chiavi, codice o nome del file.
  typedef void (*StepReport)(ActivationStep step, bool ok);
  Vault(CardStore& card, KeyStore& store);

  void begin();    // all'avvio
  void refresh();  // ritenta la microSD e ricontrolla il file
  VaultState state() const { return state_; }
  bool recording() const { return state_ == VaultState::Recording; }
  bool configured() const { return state_ != VaultState::NotConfigured; }
  bool suspended() const { return configured() && !recording(); }
  bool cardReady() { return card_.mounted() || card_.mount(); }

  // Inizia un diario nuovo, in un file nuovo. Prima di questa chiamata nulla
  // viene scritto. Il codice non viene conservato in nessuna forma. Se fallisce
  // non lascia ne' il file nuovo ne' un diario attivo; quello di prima resta.
  bool activate(const uint8_t (&entropy)[kEntropySize]);
  // Diari attivati da quando e' acceso: distingue un diario nuovo dal precedente.
  uint32_t activations() const { return activations_; }
  ActivationStep failedStep() const { return failed_; }  // None = riuscita
  void onActivationStep(StepReport report) { report_ = report; }
  // Il proprietario sceglie di proseguire dopo una perdita; resta annotato.
  bool acceptLoss();

  // Per il registro energia, che ha un file suo. nullptr = non si puo' scrivere ora.
  const WriteKeys* writeKeys() const { return recording() ? &keys_ : nullptr; }

  uint32_t pendingRefuel() const { return pending_; }
  void setPendingRefuel(uint32_t number);

  uint32_t goodLines() const { return good_; }
  uint32_t badLines() const { return bad_; }
  uint32_t missingLines() const { return lastInFile_ > good_ ? lastInFile_ - good_ : 0; }

  // Da DiaryWriter.
  uint32_t nextNumber() override { return nextNumber_; }
  bool append(uint32_t number, const char* text, size_t length) override;

 private:
  bool scan();
  void scanLine(const char* line, size_t length, bool tooLong);
  bool createFile(const WriteKeys& keys);
  bool checkNewFile(const WriteKeys& keys);
  bool step(ActivationStep step, bool ok);
  bool storeNewDiary(const WriteKeys& keys);

  CardStore& card_;
  KeyStore& store_;
  VaultState state_;
  WriteKeys keys_;
  char name_[24];
  uint32_t good_, bad_, lastInFile_, nextNumber_, pending_;
  bool tailDirty_;  // il file finisce a meta' riga
  uint32_t activations_;
  ActivationStep failed_;
  StepReport report_;
};
