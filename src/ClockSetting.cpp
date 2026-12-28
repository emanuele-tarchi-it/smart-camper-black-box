#include "ClockSetting.h"

#include <Preferences.h>

#include "Log.h"

static const char kKey[] = "legale";

bool loadAutomaticSummerTime() {
  Preferences preferences;
  if (!preferences.begin("scbb", false)) return true;
  const bool automatic = !preferences.isKey(kKey) || preferences.getBool(kKey, true);
  preferences.end();
  return automatic;
}

void saveAutomaticSummerTime(bool automatic) {
  Preferences preferences;
  if (!preferences.begin("scbb", false) || preferences.putBool(kKey, automatic) != 1) {
    LOG("ERR", "impostazione dell'ora non salvata: vale fino allo spegnimento");
  } else {
    LOG("ORA", "ora legale automatica: %s", automatic ? "si" : "no");
  }
  preferences.end();
}
