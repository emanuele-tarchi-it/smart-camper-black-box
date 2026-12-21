#include "TrackFilter.h"

const TrackSettings kDefaultTrackSettings = {
    5,       // satelliti
    400,     // HDOP 4,00
    833,     // 3 km/h
    10.0,    // metri
    41.7,    // 150 km/h: ben oltre un Ducato 2.5D mansardato
    5000,    // 5 s
    900000,  // 15 minuti
};

namespace {
const double kJumpTolerance = 30.0;  // errore normale di una posizione, metri
const uint8_t kJumpsToGiveUp = 5;
}  // namespace

TrackFilter::TrackFilter(const TrackSettings& settings)
    : settings_(settings),
      hasAnchor_(false),
      anchor_(),
      anchorMs_(0),
      lastGoodMs_(0),
      moving_(false),
      jumpsInARow_(0),
      rejectedJumps_(0),
      bridgedMetres_(0),
      lostGaps_(0) {}

void TrackFilter::anchorAt(const Sample& sample) {
  hasAnchor_ = true;
  anchor_ = sample.position;
  anchorMs_ = sample.timeMs;
  jumpsInARow_ = 0;
}

double TrackFilter::update(const Sample& s) {
  const bool usable = s.fix && s.satellites >= settings_.minSatellites && s.hdopCenti > 0 &&
                      s.hdopCenti <= settings_.maxHdopCenti;
  if (!usable) {
    moving_ = false;
    return 0;
  }
  if (!hasAnchor_) {
    anchorAt(s);
    lastGoodMs_ = s.timeMs;
    return 0;
  }

  const uint32_t gap = s.timeMs - lastGoodMs_;
  const double distance = distanceMetres(anchor_, s.position);
  const double seconds = (s.timeMs - anchorMs_) / 1000.0;

  if (distance > settings_.maxSpeedMs * seconds + kJumpTolerance) {
    ++rejectedJumps_;
    // Se la nuova posizione insiste, era sbagliata quella vecchia: si riparte
    // da qui senza inventare la strada in mezzo.
    if (++jumpsInARow_ >= kJumpsToGiveUp) {
      anchorAt(s);
      ++lostGaps_;
    }
    lastGoodMs_ = s.timeMs;
    return 0;
  }
  jumpsInARow_ = 0;
  lastGoodMs_ = s.timeMs;
  moving_ = s.speedMmS >= settings_.minSpeedMmS;

  if (gap > settings_.maxGapMs) {
    if (distance > kJumpTolerance) ++lostGaps_;
    anchorAt(s);
    return 0;
  }
  if (gap > settings_.gapMs && distance > kJumpTolerance) {
    anchorAt(s);
    bridgedMetres_ += distance;  // linea retta: di solito meno della strada vera
    return distance;
  }
  if (!moving_ || distance < settings_.minStepMetres) return 0;
  anchorAt(s);
  return distance;
}
