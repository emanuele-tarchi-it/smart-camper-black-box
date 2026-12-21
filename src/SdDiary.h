// File del diario sulla microSD.
#pragma once
#include "Diary.h"

class SdDiary : public DiarySink {
 public:
  SdDiary() : mounted_(false) {}
  // Monta la scheda e rilegge il diario. Si puo' richiamare se la scheda manca.
  bool begin(Diary& diary);
  bool mounted() const { return mounted_; }
  bool append(const char* data, size_t length) override;

 private:
  bool mounted_;
};
