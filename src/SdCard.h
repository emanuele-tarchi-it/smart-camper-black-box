// microSD del Core Basic, per la custodia del diario. Vede solo righe gia' cifrate.
#pragma once
#include <SD.h>

#include "Vault.h"

class SdCard : public CardStore {
 public:
  SdCard() : mounted_(false) {}
  bool mount() override;
  bool mounted() const override { return mounted_; }
  bool exists(const char* name) override;
  bool append(const char* name, const char* data, size_t length) override;
  bool open(const char* name) override;
  int read(char* data, size_t size) override;
  void close() override;
  bool remove(const char* name) override;

 private:
  bool sizeOf(const char* name, size_t& size);

  bool mounted_;
  File file_;
};
