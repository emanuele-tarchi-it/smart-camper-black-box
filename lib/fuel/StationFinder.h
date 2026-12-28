// Il file dei distributori, usato con prudenza: controllato per intero prima di
// fidarsi, aperto solo per il tempo di una ricerca. Se manca o e' rovinato la
// risposta e' "nessun distributore" e tutto il resto continua.
#pragma once
#include "StationIndex.h"

// Un file che si puo' aprire e chiudere: microSD nel firmware, memoria nei test.
class StationSource : public ByteSource {
 public:
  virtual bool open() = 0;  // false = scheda o file assenti
  virtual void close() = 0;
};

enum class StationFile : uint8_t { NotChecked, Missing, Damaged, Ready };

class StationFinder {
 public:
  static const uint32_t kMaxFileSize = 2000000;  // oltre, il controllo bloccherebbe troppo i pulsanti

  explicit StationFinder(StationSource& source)
      : source_(source), index_(source), state_(StationFile::NotChecked), verified_(false), verifiedCrc_(0), verifiedSize_(0) {}
  // Rilegge tutto il file. Ritenta anche se prima mancava.
  bool check();
  // Metri dal distributore piu' vicino, -1 = nessuno entro maxMetres o file non
  // utilizzabile. Se la scheda e' stata cambiata, prima ricontrolla tutto.
  double nearestMetres(const GeoPoint& point, double maxMetres);

  StationFile state() const { return state_; }
  uint32_t stationCount() const { return index_.stationCount(); }
  uint32_t createdUtc() const { return index_.createdUtc(); }
  const char* attribution() const { return index_.attribution(); }

 private:
  bool openVerified();
  StationSource& source_;
  StationIndex index_;
  StationFile state_;
  bool verified_;
  uint32_t verifiedCrc_, verifiedSize_;
};

// Divide l'attribuzione in due righe, a uno spazio. Cio' che non ci sta viene tagliato.
void splitAttribution(const char* text, char (&first)[40], char (&second)[40]);
