#include "GpsReceiver.h"

#include "Config.h"
#include "Log.h"

namespace {
HardwareSerial& gpsSerial = Serial2;
// Velocita' predefinite dei moduli M5Stack (docs/m2-gps-odometer.md).
const uint32_t kBauds[] = {9600, 38400};
const uint32_t kBaudTrialMs = 4000;
}  // namespace

GpsReceiver::GpsReceiver()
    : enabled_(false),
      baudIndex_(0),
      lastValidMs_(0),
      everValid_(false),
      everFixed_(false),
      fixMs_(0),
      lastLogMs_(0),
      badSentences_(0) {}

void GpsReceiver::begin() {
  enabled_ = SCBB_GPS_RX_PIN >= 0;
  if (!enabled_) {
    LOG("GPS", "spento: SCBB_GPS_RX_PIN non configurato");
    return;
  }
  gpsSerial.setRxBufferSize(1024);
  gpsSerial.begin(kBauds[baudIndex_], SERIAL_8N1, SCBB_GPS_RX_PIN, -1);
  lastValidMs_ = millis();
  LOG("GPS", "ascolto su GPIO %d a %lu baud", SCBB_GPS_RX_PIN, static_cast<unsigned long>(kBauds[baudIndex_]));
}

double GpsReceiver::poll() {
  if (!enabled_) return 0;
  double metres = 0;
  // Limite per giro: anche con dati a raffica i pulsanti restano pronti.
  for (int i = 0; i < 512 && gpsSerial.available() > 0; ++i) {
    const NmeaParser::Event event = parser_.feed(static_cast<char>(gpsSerial.read()));
    if (event == NmeaParser::Event::None) continue;
    if (event == NmeaParser::Event::Bad) {
      ++badSentences_;
      continue;
    }
    const uint32_t now = millis();
    lastValidMs_ = now;
    everValid_ = true;
    if (event != NmeaParser::Event::Rmc) continue;
    const GpsData& d = parser_.data();
    if (d.fix) {
      everFixed_ = true;
      fixMs_ = now;
    }
    const MotionTracker::Sample sample = {now, d.fix, d.position, d.speedMmS, d.satellites, d.hdopCenti};
    metres += motion_.update(sample);
  }
  if (!everValid_ && millis() - lastValidMs_ >= kBaudTrialMs) {
    baudIndex_ = (baudIndex_ + 1) % (sizeof(kBauds) / sizeof(kBauds[0]));
    gpsSerial.updateBaudRate(kBauds[baudIndex_]);
    lastValidMs_ = millis();
  }
  logStatus();
  return metres;
}

// La posizione non va mai nel log seriale.
void GpsReceiver::logStatus() {
  if (millis() - lastLogMs_ < 30000) return;
  lastLogMs_ = millis();
  const GpsData& d = parser_.data();
  if (!everValid_) {
    LOG("GPS", "nessuna frase valida, provo a %lu baud (%lu scartate)", static_cast<unsigned long>(kBauds[baudIndex_]),
        static_cast<unsigned long>(badSentences_));
    return;
  }
  const MotionDiagnostics& m = motion_.diagnostics();
  LOG("GPS", "fix %s, satelliti %u, HDOP %u.%02u, frasi scartate %lu", d.fix ? "si" : "no", d.satellites,
      d.hdopCenti / 100, d.hdopCenti % 100, static_cast<unsigned long>(badSentences_));
  LOG("MOTO", "%s; metri: viaggio %.0f, avvio %.0f, galleria %.0f, scartati %.0f; partenze %lu, soste %lu, scartate %lu",
      motionName(motion_.state()), m.drivenMetres, m.startMetres, m.bridgedMetres, m.discardedMetres,
      static_cast<unsigned long>(m.departures), static_cast<unsigned long>(m.stops),
      static_cast<unsigned long>(m.abandoned));
  LOG("MOTO", "da fermi: metri evitati da picchi %.0f, da segnale %.0f; picchi %lu, massimo %.1f km/h, deriva %.0f m",
      m.falseSpikeMetres, m.falseGapMetres, static_cast<unsigned long>(m.spikes), m.maxParkedMmS * 0.0036,
      m.maxDriftMetres);
  LOG("MOTO", "segnale debole %lu min, salti %lu, tratti persi %lu", static_cast<unsigned long>(m.weakMs / 60000),
      static_cast<unsigned long>(m.rejectedJumps), static_cast<unsigned long>(m.lostGaps));
}

void GpsReceiver::fill(GpsView& view) const {
  const GpsData& d = parser_.data();
  view.enabled = enabled_;
  view.receiving = everValid_ && millis() - lastValidMs_ < 5000;
  view.everFixed = everFixed_;
  view.fixMs = fixMs_;
  view.position = d.position;
  view.speedMmS = d.speedMmS;
  view.satellites = d.satellites;
  view.hdopCenti = d.hdopCenti;
  view.timeValid = d.timeValid;
  view.utcSeconds = d.utcSeconds;
  view.motion = motion_.state();
  view.diagnostics = motion_.diagnostics();
}
