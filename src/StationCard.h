// Il file dei distributori sulla microSD, in sola lettura. Sta aperto solo durante
// un controllo o una ricerca: tra uno e l'altra la scheda puo' essere tolta o rimontata.
#pragma once
#include <SD.h>

#include "SdCard.h"
#include "StationFinder.h"

class StationCard : public StationSource {
 public:
  explicit StationCard(SdCard& card) : card_(card), size_(0) {}
  bool open() override;
  void close() override;
  uint32_t size() override { return size_; }
  bool read(uint32_t offset, uint8_t* out, size_t length) override;

 private:
  bool openFile();
  SdCard& card_;
  File file_;
  uint32_t size_;
};
