#include "Notices.h"

#include <stdio.h>

const char* protectionText(uint8_t bit) {
  static const char* const kTexts[] = {
      "CELLA: TENSIONE ALTA",   "CELLA: TENSIONE BASSA",    "TENSIONE TOTALE ALTA",     "TENSIONE TOTALE BASSA",
      "CARICA: TEMP. ALTA",   "CARICA: TEMP. BASSA",    "SCARICA: TEMP. ALTA",    "SCARICA: TEMP. BASSA",
      "CARICA: CORR. ALTA",  "SCARICA: CORR. ALTA",   "CORTO CIRCUITO",           "BMS: ERRORE INTERNO",
      "BMS: BLOCCO SOFTWARE"};
  return bit < sizeof(kTexts) / sizeof(kTexts[0]) ? kTexts[bit] : "PROTEZIONE IGNOTA";
}

NoticeList::NoticeList(const BmsSnapshot& snapshot) : items_(), count_(0) {
  if (!snapshot.hasBasic) return;
  for (uint8_t bit = 0; bit < 16; ++bit) {
    if (snapshot.basic.protection & (1u << bit)) add(Notice::Level::Alarm, protectionText(bit));
  }
  if (!(snapshot.basic.fetStatus & 1)) add(Notice::Level::Warning, "CARICA DISATTIVATA");
  if (!(snapshot.basic.fetStatus & 2)) add(Notice::Level::Warning, "SCARICA DISATTIVATA");
  if (snapshot.sameNameCount > 1) {
    char text[sizeof(Notice::text)];
    snprintf(text, sizeof(text), "%u BMS OMONIMI", snapshot.sameNameCount);
    add(Notice::Level::Warning, text);
  }
}

void NoticeList::add(Notice::Level level, const char* text) {
  if (count_ >= kMax) return;
  items_[count_].level = level;
  snprintf(items_[count_].text, sizeof(items_[count_].text), "%s", text);
  ++count_;
}
