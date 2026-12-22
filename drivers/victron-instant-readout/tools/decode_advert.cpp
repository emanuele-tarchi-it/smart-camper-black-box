// Prova di concetto: decifra annunci Instant Readout copiati a mano.
// Funziona senza rete e senza Bluetooth, non salva nulla.
//
// La chiave si scrive quando richiesta e non appare: non va mai passata come
// argomento, perche' finirebbe nella cronologia del terminale.
// Poi un annuncio per riga, con o senza "E102" e "0x" davanti.
#include <InstantReadout.h>
#include <Aes128.h>
#include <stdio.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

using namespace vanlibre;
using namespace victron;

namespace {

bool readLine(char* out, int size) {
  if (fgets(out, size, stdin) == nullptr) return false;
  out[strcspn(out, "\r\n")] = '\0';
  return true;
}

bool readKey(InstantReadoutSource& source) {
  char text[80];
  termios before;
  const bool terminal = isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &before) == 0;
  if (terminal) {
    termios silent = before;
    silent.c_lflag &= ~static_cast<tcflag_t>(ECHO);
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &silent);
    fputs("Chiave (non si vede mentre la scrivi): ", stderr);
  }
  const bool read = readLine(text, sizeof(text));
  if (terminal) {
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &before);
    fputs("\nAnnunci, uno per riga (Ctrl+D per finire):\n", stderr);
  }
  const bool ok = read && source.setKey(text);
  wipe(text, sizeof(text));
  return ok;
}

size_t readHex(const char* text, uint8_t* out, size_t size) {
  size_t digits = 0;
  uint8_t bytes[64];
  if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) text += 2;
  for (; *text; ++text) {
    if (strchr(" :-<>", *text)) continue;
    unsigned value;
    const char one[2] = {*text, '\0'};
    if (!strchr("0123456789abcdefABCDEF", *text) || sscanf(one, "%x", &value) != 1 || digits >= 2 * sizeof(bytes)) return 0;
    bytes[digits / 2] = static_cast<uint8_t>(digits % 2 ? (bytes[digits / 2] << 4 | value) : value);
    ++digits;
  }
  if (digits < 6 || digits % 2) return 0;
  const bool hasCompany = bytes[0] == 0xE1 && bytes[1] == 0x02;
  const size_t offset = hasCompany ? 0 : 2;
  const size_t length = digits / 2 + offset;
  if (length > size) return 0;
  out[0] = 0xE1;
  out[1] = 0x02;
  memcpy(out + offset, bytes, digits / 2);
  return length;
}

void show(const char* name, const Value& v, double divisor, const char* unit, int decimals) {
  if (v.known()) printf("  %-20s %.*f %s%s\n", name, decimals, v.amount / divisor, unit,
                        v.origin == Origin::Calculated ? "  (calcolato)" : v.origin == Origin::Estimated ? "  (stima)" : "");
}

void show(const PowerReading& r) {
  static const char* const kKinds[] = {"?", "Misuratore di batteria", "Caricatore DC-DC", "Regolatore solare", "Caricatore da rete"};
  static const char* const kStages[] = {"sconosciuto", "spento", "basso consumo", "guasto", "bulk", "absorption", "float", "storage",
                                        "equalize", "inverter", "alimentatore", "avvio", "recondition", "battery safe", "controllo esterno"};
  printf("%s%s\n", kKinds[static_cast<int>(r.kind)], r.confidence == Confidence::Provisional ? "  [formato provvisorio]" : "");
  show("Tensione batteria", r.voltageMv, 1000, "V", 2);
  show("Corrente batteria", r.currentMa, 1000, "A", 3);
  show("Potenza batteria", r.powerMw, 1000, "W", 1);
  show("Carica", r.socPermille, 10, "%", 1);
  show("Consumati", r.consumedMah, 1000, "Ah", 1);
  show("Autonomia", r.remainingMinutes, 60, "h", 1);
  show("Tensione ingresso", r.inputVoltageMv, 1000, "V", 2);
  show("Potenza pannelli", r.inputPowerMw, 1000, "W", 0);
  show("Energia di oggi", r.yieldTodayWh, 1000, "kWh", 2);
  show("Corrente carichi", r.loadCurrentMa, 1000, "A", 1);
  show("Batteria motore", r.starterVoltageMv, 1000, "V", 2);
  show("Punto medio", r.midpointVoltageMv, 1000, "V", 2);
  show("Temperatura", r.temperatureDeciC, 10, "C", 1);
  if (r.stageReported) printf("  %-20s %s (codice %u)\n", "Stato", kStages[static_cast<int>(r.stage)], r.stageCode);
  if (r.errorReported) printf("  %-20s %u%s\n", "Errore", r.errorCode, r.errorCode ? "" : " (nessuno)");
  for (uint8_t bit = 0; bit < 16; ++bit) {
    if (r.alarmReported && (r.alarmBits >> bit & 1)) printf("  %-20s %s\n", "Allarme", alarmText(bit) ? alarmText(bit) : "sconosciuto");
  }
  for (uint8_t bit = 0; bit < 32; ++bit) {
    if (r.offReasonReported && (r.offReasonBits >> bit & 1)) printf("  %-20s %s\n", "Motivo spento", offReasonText(bit) ? offReasonText(bit) : "sconosciuto");
  }
  if (r.kind == SourceKind::DcDcCharger) puts("  Corrente             non trasmessa dal dispositivo");
}

}  // namespace

int main(int argc, char**) {
  if (argc > 1) {
    fputs("Nessun argomento: la chiave non va mai scritta nel comando.\n", stderr);
    return 2;
  }
  InstantReadoutSource source;
  if (!readKey(source)) {
    fputs("Chiave non valida: servono 32 cifre esadecimali.\n", stderr);
    return 1;
  }
  char line[200];
  uint32_t now = 0;
  while (readLine(line, sizeof(line))) {
    if (line[0] == '\0') continue;
    uint8_t data[80];
    const size_t length = readHex(line, data, sizeof(data));
    const Outcome outcome = length ? source.onAdvertisement(data, length, ++now) : Outcome::TooShort;
    if (outcome != Outcome::Ok) {
      printf("Annuncio non letto: %s\n", toString(outcome));
      continue;
    }
    if (source.reading() != nullptr) show(*source.reading());
    else puts("Annuncio plausibile. Servono tre annunci diversi per mostrare i valori.");
  }
  if (source.reading() == nullptr) printf("Nessun valore mostrato: %s\n", toString(source.status(now)));
  return source.reading() == nullptr;
}
