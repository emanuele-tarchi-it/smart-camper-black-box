#include "MotionTracker.h"

const MotionSettings kDefaultMotionSettings = {
    5, 6,          // satelliti: utilizzabile, buono
    400, 300,      // HDOP 4,00 e 3,00
    833,           // 3 km/h
    1389,          // 5 km/h
    2778,          // 10 km/h
    5556,          // 20 km/h
    3000,          // 3 s
    10000, 60000, 30000,   // 10 s, 60 s, 30 s
    100, 300, 300,         // metri
    120000,        // 2 minuti
    600000,        // 10 minuti
    10000,         // 10 s
    300000,        // 5 minuti
    15,            // metri
    10,            // metri
    5000, 900000,  // 5 s, 15 minuti
    4167,          // 15 km/h
    1389, 36111,   // 5 e 130 km/h
    4000,          // 4 m/s2
};

namespace {
const double kJumpTolerance = 30.0;  // errore normale di una posizione, metri
const uint8_t kJumpsToGiveUp = 5;
const uint32_t kMeanPoints = 120;    // il punto medio segue piano la deriva
const uint32_t kMaxTickMs = 2000;    // un punto non vale mai piu' di due secondi

double fasterMs(int32_t a, int32_t b) { return (a > b ? a : b) / 1000.0; }
}  // namespace

MotionTracker::MotionTracker(const MotionSettings& settings)
    : settings_(settings), diag_(), state_(Motion::Parked), started_(false), hasLast_(false), lastSampleMs_(0), last_(),
      jumpsInARow_(0), anchor_(), running_(false), runMs_(0), runPoint_(), spiking_(false), startPoint_(), startMs_(0),
      lastCreepMs_(0), fastMs_(0), slowMs_(0), weakFastMs_(0), pendingMetres_(0), slow_(false), slowSinceMs_(0),
      slowPoint_(), departedMs_(0), haltMs_(0), haltPoint_(), meanLat_(0), meanLon_(0), meanCount_(0), shadow_(),
      falseBeforeRun_(0) {}

bool MotionTracker::usable(const Sample& s) const {
  return s.fix && s.satellites >= settings_.minSatellites && s.hdopCenti > 0 && s.hdopCenti <= settings_.maxHdopCenti;
}

double MotionTracker::update(const Sample& s) {
  const uint32_t tick = started_ ? s.timeMs - lastSampleMs_ : 0;
  started_ = true;
  lastSampleMs_ = s.timeMs;
  if (!usable(s)) {  // senza segnale non si decide nulla
    diag_.weakMs += tick;
    running_ = false;
    return 0;
  }
  if (!hasLast_) {
    hasLast_ = true;
    last_ = s;
    park(s);
  }
  const uint32_t gap = s.timeMs - last_.timeMs;
  if (gap <= settings_.gapMs && jumped(s)) return 0;
  jumpsInARow_ = 0;

  const bool spike = gap > 0 && s.speedMmS - last_.speedMmS > static_cast<double>(settings_.maxRiseMmS2) * gap / 1000;
  double metres = 0;
  switch (state_) {
    case Motion::Parked: parked(s, gap, spike); break;
    case Motion::MaybeDeparting: metres = departing(s, gap < kMaxTickMs ? gap : kMaxTickMs, gap, spike); break;
    case Motion::Driving: metres = gap > settings_.gapMs ? resumeAfterGap(s, gap) : driving(s); break;
    case Motion::MaybeStopping:
      metres = gap > settings_.gapMs ? resumeAfterGap(s, gap) : stopping(s, spike);
      break;
  }
  last_ = s;
  return metres;
}

// Un salto si giudica dall'ultimo punto valido, non dall'ultimo contato: da
// fermi quello puo' avere ore, e qualunque distanza sembrerebbe possibile.
bool MotionTracker::jumped(const Sample& s) {
  const double seconds = (s.timeMs - last_.timeMs) / 1000.0;
  const double possible = fasterMs(s.speedMmS, last_.speedMmS) * 1.5 * seconds + kJumpTolerance;
  if (distanceMetres(last_.position, s.position) <= possible) return false;
  ++diag_.rejectedJumps;
  running_ = false;
  if (++jumpsInARow_ < kJumpsToGiveUp) return true;
  // La nuova posizione insiste: era sbagliata quella vecchia. Si riparte da
  // qui senza inventare la strada in mezzo.
  jumpsInARow_ = 0;
  slow_ = false;  // l'inizio della frenata era nella posizione sbagliata
  ++diag_.lostGaps;
  last_ = s;
  anchorAt(s);
  if (state_ == Motion::Parked) {
    park(s);
  } else if (state_ == Motion::MaybeDeparting) {
    giveUp(s);
  }
  shadow_ = s.position;
  return true;
}

// Movimento oltre creepMmS senza interruzioni. Vero dopo confirmMs.
bool MotionTracker::trackRun(const Sample& s, bool spike) {
  if (s.speedMmS < settings_.creepMmS || spike) {
    running_ = false;
    return false;
  }
  if (!running_) {
    running_ = true;
    runMs_ = s.timeMs;
    runPoint_ = last_.position;  // un attimo prima: i primi metri contano
    falseBeforeRun_ = diag_.falseSpikeMetres;
  }
  return s.timeMs - runMs_ >= settings_.confirmMs;
}

void MotionTracker::park(const Sample& s) {
  state_ = Motion::Parked;
  running_ = spiking_ = slow_ = false;
  meanCount_ = 0;
  shadow_ = s.position;
}

void MotionTracker::giveUp(const Sample& s) {
  ++diag_.abandoned;
  diag_.discardedMetres += pendingMetres_;
  park(s);
}

// Che cosa avrebbe contato il filtro precedente. Serve a capire dalla prova
// reale quale causa pesa di piu'; non entra mai nell'odometro.
void MotionTracker::shadow(const Sample& s, uint32_t gap) {
  const double distance = distanceMetres(shadow_, s.position);
  if (gap > settings_.maxGapMs) {
    shadow_ = s.position;
  } else if (gap > settings_.gapMs && distance > kJumpTolerance) {
    diag_.falseGapMetres += distance;
    shadow_ = s.position;
  } else if (s.speedMmS >= settings_.haltMmS && distance >= settings_.minStepMetres) {
    diag_.falseSpikeMetres += distance;
    shadow_ = s.position;
  }
}

void MotionTracker::parked(const Sample& s, uint32_t gap, bool spike) {
  if (gap > settings_.gapMs) running_ = false;
  if (trackRun(s, spike)) {
    state_ = Motion::MaybeDeparting;
    startPoint_ = runPoint_;
    startMs_ = runMs_;
    lastCreepMs_ = s.timeMs;
    fastMs_ = slowMs_ = weakFastMs_ = 0;
    pendingMetres_ = 0;
    anchor_ = runPoint_;
    spiking_ = false;
    diag_.falseSpikeMetres = falseBeforeRun_;
    return;
  }
  shadow(s, gap);
  const bool fast = s.speedMmS >= settings_.haltMmS;
  if (spiking_ && !fast) ++diag_.spikes;
  spiking_ = fast;
  if (s.speedMmS > diag_.maxParkedMmS) diag_.maxParkedMmS = s.speedMmS;

  if (meanCount_ < kMeanPoints) ++meanCount_;
  if (meanCount_ == 1) {
    meanLat_ = s.position.latE7;
    meanLon_ = s.position.lonE7;
  } else {
    meanLat_ += (s.position.latE7 - meanLat_) / meanCount_;
    meanLon_ += (s.position.lonE7 - meanLon_) / meanCount_;
  }
  const GeoPoint mean = {static_cast<int32_t>(meanLat_), static_cast<int32_t>(meanLon_)};
  const double drift = distanceMetres(mean, s.position);
  if (drift > diag_.maxDriftMetres) diag_.maxDriftMetres = drift;
}

// Aggiunge il tratto dall'ultimo punto contato, se e' abbastanza lungo.
double MotionTracker::step(const Sample& s) {
  if (s.speedMmS < settings_.haltMmS) return 0;
  const double distance = distanceMetres(anchor_, s.position);
  if (distance < settings_.minStepMetres) return 0;
  anchorAt(s);
  return distance;
}

double MotionTracker::departing(const Sample& s, uint32_t dt, uint32_t gap, bool spike) {
  if (gap > settings_.gapMs) {
    // Senza segnale una possibile partenza si prosegue solo se lo spostamento
    // si spiega con la velocita' vista prima e dopo.
    const double possible = fasterMs(s.speedMmS, last_.speedMmS) * 1.5 * gap / 1000 + kJumpTolerance;
    if (distanceMetres(last_.position, s.position) > possible) {
      ++diag_.lostGaps;
      giveUp(s);
      return 0;
    }
  }
  pendingMetres_ += step(s);
  if (s.speedMmS >= settings_.creepMmS) lastCreepMs_ = s.timeMs;
  if (!spike) {
    const bool good = s.satellites >= settings_.goodSatellites && s.hdopCenti <= settings_.goodHdopCenti;
    if (good && s.speedMmS >= settings_.departMmS) fastMs_ += dt;
    if (good && s.speedMmS >= settings_.creepMmS) slowMs_ += dt;
    if (s.speedMmS >= settings_.weakDepartMmS) weakFastMs_ += dt;
    const double distance = distanceMetres(startPoint_, s.position);
    // Serve sempre un movimento in corso: la sola deriva non conferma nulla.
    if (s.speedMmS >= settings_.creepMmS &&
        ((fastMs_ >= settings_.departMs && distance >= settings_.departMetres) ||
         (slowMs_ >= settings_.slowDepartMs && distance >= settings_.slowDepartMetres) ||
         (weakFastMs_ >= settings_.weakDepartMs && distance >= settings_.weakDepartMetres))) {
      state_ = Motion::Driving;
      departedMs_ = startMs_;
      running_ = slow_ = false;
      ++diag_.departures;
      diag_.startMetres += pendingMetres_;
      return pendingMetres_;
    }
  }
  if (s.timeMs - lastCreepMs_ >= settings_.giveUpMs || s.timeMs - startMs_ >= settings_.maxCandidateMs) giveUp(s);
  return 0;
}

double MotionTracker::driving(const Sample& s) {
  if (s.speedMmS >= settings_.haltMmS) {
    slow_ = false;
  } else if (!slow_) {
    slow_ = true;
    slowSinceMs_ = s.timeMs;
    slowPoint_ = s.position;
  } else if (s.timeMs - slowSinceMs_ >= settings_.slowDownMs) {
    state_ = Motion::MaybeStopping;
    haltMs_ = slowSinceMs_;
    haltPoint_ = slowPoint_;
    running_ = slow_ = false;
    shadow_ = s.position;
    const double tail = distanceMetres(anchor_, slowPoint_);  // la frenata, sotto il passo minimo
    diag_.drivenMetres += tail;
    return tail;
  }
  const double metres = step(s);
  diag_.drivenMetres += metres;
  return metres;
}

double MotionTracker::stopping(const Sample& s, bool spike) {
  if (trackRun(s, spike)) {
    const double distance = distanceMetres(runPoint_, s.position);
    if (distance >= settings_.resumeMetres) {
      state_ = Motion::Driving;
      running_ = false;
      anchorAt(s);
      diag_.drivenMetres += distance;
      diag_.falseSpikeMetres = falseBeforeRun_;
      return distance;
    }
  } else if (s.timeMs - haltMs_ >= settings_.stopMs) {
    ++diag_.stops;
    park(s);
    return 0;
  }
  shadow(s, 0);
  return 0;
}

// Segnale tornato dopo un'interruzione, in viaggio o quasi fermi.
double MotionTracker::resumeAfterGap(const Sample& s, uint32_t gap) {
  running_ = false;
  const double distance = distanceMetres(last_.position, s.position);
  const double averageMmS = distance * 1e6 / gap;
  const double nearby = settings_.tunnelMinMmS * 1e-6 * gap + kJumpTolerance;
  const bool wasSlow = state_ == Motion::MaybeStopping || slow_;
  const uint32_t stillSince = state_ == Motion::MaybeStopping ? haltMs_ : slow_ ? slowSinceMs_ : last_.timeMs;
  const GeoPoint stillPoint = state_ == Motion::MaybeStopping ? haltPoint_ : slow_ ? slowPoint_ : last_.position;
  slow_ = false;
  if (distance <= nearby) {
    if (!wasSlow && gap < settings_.stopMs && last_.speedMmS >= settings_.haltMmS && s.speedMmS >= settings_.haltMmS) {
      const double metres = step(s);  // breve buco a passo lento
      diag_.drivenMetres += metres;
      return metres;
    }
    // Quasi lo stesso posto: garage, tettoia o segnale scarso da fermi.
    if (state_ == Motion::MaybeStopping) shadow(s, gap);
    anchorAt(s);
    if (s.timeMs - stillSince >= settings_.stopMs) {
      haltMs_ = stillSince;
      haltPoint_ = stillPoint;
      ++diag_.stops;
      park(s);
    }
    return 0;
  }
  state_ = Motion::Driving;
  if (!wasSlow && gap <= settings_.maxGapMs && last_.speedMmS >= settings_.tunnelEntryMmS &&
      averageMmS <= settings_.tunnelMaxMmS) {
    const double metres = distanceMetres(anchor_, s.position);  // linea retta: di solito meno della strada vera
    anchorAt(s);
    diag_.bridgedMetres += metres;
    return metres;
  }
  ++diag_.lostGaps;
  anchorAt(s);
  return 0;
}
