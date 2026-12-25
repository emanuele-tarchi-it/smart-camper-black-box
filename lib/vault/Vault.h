// Custodia del diario: cifra cio' che Diary scrive e decide se si puo' registrare.
// Non conosce ne' la microSD ne' la memoria del M5Stack, che stanno dietro due
// interfacce: nei test sono finte.
#pragma once
#include "Diary.h"
#include "DiaryCrypto.h"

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
};

class KeyStore {
 public:
  enum class Status : uint8_t { Missing, Found, Error };
  virtual ~KeyStore() {}
  virtual Status load(uint8_t (&bytes)[kKeyRecordSize]) = 0;
  virtual bool save(const uint8_t (&bytes)[kKeyRecordSize]) = 0;
  // Ultimo numero di riga scritto: rivela un file accorciato o sostituito.
  virtual uint32_t lastNumber() = 0;
  virtual bool saveLastNumber(uint32_t number) = 0;
  virtual uint8_t failures() = 0;
  virtual bool saveFailures(uint8_t count) = 0;
};

enum class VaultState : uint8_t {
  NotConfigured,  // il proprietario non ha ancora scelto: non si registra nulla
  KeyError,       // chiavi illeggibili: non si registra
  NoCard,         // microSD assente o illeggibile
  FileMissing,    // la microSD non contiene questo diario
  FileShortened,  // mancano le ultime righe
  Locked,         // registra, ma non si puo' leggere
  Reading,        // PIN corretto, rilettura in corso
  Unlocked
};

enum class UnlockResult : uint8_t { Ok, WrongPin, Wait, NoMemory, NotNow };

class Vault : public DiarySink {
 public:
  Vault(CardStore& card, KeyStore& store);

  void begin(Diary& diary);    // all'avvio
  void refresh(Diary& diary);  // ritenta la microSD e ricontrolla il file
  VaultState state() const { return state_; }
  bool recording() const { return state_ == VaultState::Locked || state_ == VaultState::Unlocked; }
  bool configured() const { return state_ != VaultState::NotConfigured; }

  bool cardReady() { return card_.mounted() || card_.mount(); }
  // Attiva un diario nuovo. Prima di questa chiamata nulla viene scritto.
  bool activate(const uint8_t (&entropy)[kEntropySize], const char* pin, Diary& diary);
  // Riprende un diario esistente dal codice di recupero, con un PIN nuovo.
  bool hasDiaryFor(const uint8_t (&entropy)[kEntropySize]);
  bool restore(const uint8_t (&entropy)[kEntropySize], const char* pin, Diary& diary);

  UnlockResult unlock(const char* pin, uint32_t nowMs, Diary& diary);
  uint32_t waitMs(uint32_t nowMs) const;  // attesa dopo troppi PIN sbagliati
  // Rilettura a pezzi, per non fermare display e GPS. true = ancora da finire.
  bool readStep(Diary& diary, size_t maxLines);
  void lock(Diary& diary);
  // Il proprietario, con il PIN, accetta di proseguire dopo una perdita.
  UnlockResult acceptLoss(const char* pin, uint32_t nowMs, Diary& diary);

  uint32_t goodLines() const { return good_; }
  uint32_t badLines() const { return bad_; }
  uint32_t missingLines() const;

  bool append(const char* data, size_t length) override;  // da Diary

 private:
  enum class Next : uint8_t { Line, End, Error };
  Next nextLine();
  void rewind();
  bool scan(const WriteKeys& keys, const char* name);
  UnlockResult check(const char* pin, uint32_t nowMs, uint8_t (&entropy)[kEntropySize]);
  void adopt(const KeyRecord& record);
  bool createFile(const WriteKeys& keys);
  void dropSecrets();

  CardStore& card_;
  KeyStore& store_;
  VaultState state_;
  KeyRecord record_;
  char name_[24];
  uint8_t secretBox_[32];  // solo durante la rilettura
  uint32_t good_, bad_, lastInFile_, nextNumber_;
  bool tailDirty_;
  uint8_t failures_;
  uint32_t lastFailureMs_;
  // Lettura per righe.
  char chunk_[256];
  size_t chunkAt_, chunkSize_;
  char line_[kMaxRecord];
  size_t lineLength_;
  bool lineTooLong_, lineEnded_;
};
