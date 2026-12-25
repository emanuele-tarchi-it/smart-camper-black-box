// Avvisi da mostrare sul display, in ordine di importanza.
// Il significato dei bit e' in docs/bms-jbd-protocol.md.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "BmsSnapshot.h"

struct Notice {
  enum class Level : uint8_t { Warning, Alarm };
  Level level;
  char text[28];
};

const char* protectionText(uint8_t bit);

class NoticeList {
 public:
  static const size_t kMax = 20;
  explicit NoticeList(const BmsSnapshot& snapshot);
  size_t count() const { return count_; }
  const Notice& at(size_t index) const { return items_[index]; }
  // Con piu' avvisi ne mostra uno alla volta, a rotazione.
  size_t indexAt(uint32_t nowMs, uint32_t periodMs) const { return count_ == 0 ? 0 : nowMs / periodMs % count_; }

 private:
  void add(Notice::Level level, const char* text);
  Notice items_[kMax];
  size_t count_;
};
