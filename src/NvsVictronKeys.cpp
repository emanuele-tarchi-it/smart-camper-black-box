#include "NvsVictronKeys.h"

#include <nvs.h>

using victron::Slot;

// Finche' non si salva una chiave, in memoria non si scrive nulla.
static const char* nameOf(Slot slot) { return slot == Slot::Shunt ? "shunt" : "orion"; }

bool NvsVictronKeys::load(Slot slot, uint8_t (&key)[victron::kKeySize]) {
  nvs_handle_t nvs;
  if (nvs_open(space_, NVS_READONLY, &nvs) != ESP_OK) return false;
  size_t size = sizeof(key);
  const bool ok = nvs_get_blob(nvs, nameOf(slot), key, &size) == ESP_OK && size == sizeof(key);
  nvs_close(nvs);
  return ok;
}

bool NvsVictronKeys::save(Slot slot, const uint8_t (&key)[victron::kKeySize]) {
  nvs_handle_t nvs;
  if (nvs_open(space_, NVS_READWRITE, &nvs) != ESP_OK) return false;
  const bool ok = nvs_set_blob(nvs, nameOf(slot), key, sizeof(key)) == ESP_OK && nvs_commit(nvs) == ESP_OK;
  nvs_close(nvs);
  return ok;
}

bool NvsVictronKeys::remove(Slot slot) {
  nvs_handle_t nvs;
  const esp_err_t opened = nvs_open(space_, NVS_READWRITE, &nvs);
  if (opened != ESP_OK) return false;
  const esp_err_t erased = nvs_erase_key(nvs, nameOf(slot));
  const bool ok = (erased == ESP_OK || erased == ESP_ERR_NVS_NOT_FOUND) && nvs_commit(nvs) == ESP_OK;
  nvs_close(nvs);
  return ok;
}
