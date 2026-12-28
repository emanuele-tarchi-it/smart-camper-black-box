#include "RefuelPrompt.h"

const PromptSettings kDefaultPromptSettings = {80.0, 180000, 500.0, 20000.0, 2, 1800000};

RefuelPrompt::RefuelPrompt(const PromptSettings& settings)
    : settings_(settings),
      drove_(false),
      moving_(false),
      handled_(false),
      handledAt_(),
      open_(false),
      openedMs_(0),
      reminder_(false),
      question_(),
      deferred_(false),
      deferredMoment_(),
      reminders_(0),
      hasLastYes_(false),
      lastYesMetres_(0),
      driven_(0),
      position_() {}

void RefuelPrompt::defer() {
  // Si ricorda una domanda sola, la piu' recente. Le altre restano nel diario
  // come soste: a trasformarle in rifornimento pensera' la futura app.
  if (!reminder_) reminders_ = 0;
  deferredMoment_ = question_;
  deferred_ = reminders_ < settings_.maxReminders;
  open_ = false;
  reminder_ = false;
}

// Senza segnale il camper potrebbe essere ripartito: nessuna domanda nuova.
bool RefuelPrompt::needsStation(const MotionTracker& motion, const Input& in) const {
  const Motion state = motion.state();
  if (state == Motion::Driving || state == Motion::MaybeDeparting) return false;
  return drove_ && !open_ && !handled_ && in.now.hasPosition && in.nowMs - motion.haltMs() >= settings_.minStopMs;
}

void RefuelPrompt::update(const MotionTracker& motion, const Input& in) {
  const Motion state = motion.state();
  driven_ = in.drivenMetres;
  moving_ = state == Motion::Driving || state == Motion::MaybeDeparting;

  if (state == Motion::Driving) {
    drove_ = true;
    if (open_) defer();  // ripartito senza rispondere: vale "dopo"
    if (in.now.hasPosition) {
      position_ = in.now.position;
      if (handled_ && distanceMetres(handledAt_, position_) > settings_.awayMetres) handled_ = false;
    }
    return;
  }
  if (!drove_) {  // acceso da fermo: non si sa quando e' iniziata la sosta
    if (in.now.hasPosition) position_ = in.now.position;
    return;
  }
  // Picchi di velocita' e deriva non spostano ne' questo punto ne' haltMs().
  position_ = motion.haltPoint();
  if (open_ && !moving_ && in.nowMs - openedMs_ >= settings_.maxAskMs) defer();
  if (!needsStation(motion, in)) return;

  const bool nearStation = in.stationMetres >= 0 && in.stationMetres <= settings_.nearMetres;
  const bool quiet = hasLastYes_ && driven_ - lastYesMetres_ < settings_.quietMetres;
  if (nearStation && !quiet) {
    open_ = true;
    reminder_ = false;
    question_ = backdated(in.now, in.nowMs, motion.haltMs(), motion.haltPoint());
  } else if (deferred_ && !nearStation) {
    open_ = true;
    reminder_ = true;
    question_ = deferredMoment_;
    ++reminders_;
  } else {
    return;
  }
  openedMs_ = in.nowMs;
  handled_ = true;
  handledAt_ = position_;
}

RefuelPrompt::Action RefuelPrompt::answer(Answer answer) {
  if (!asking()) return Action::None;
  if (answer == Answer::Later) {
    defer();
    return Action::None;
  }
  if (reminder_) deferred_ = false;
  open_ = false;
  if (answer == Answer::No) {
    reminder_ = false;
    return Action::None;
  }
  if (!reminder_) {
    hasLastYes_ = true;
    lastYesMetres_ = driven_;
  }
  reminder_ = false;
  return Action::SaveRefuel;
}

void RefuelPrompt::refuelSavedManually() {
  if (open_ && !reminder_) open_ = false;
  handled_ = true;
  handledAt_ = position_;
  hasLastYes_ = true;
  lastYesMetres_ = driven_;
}
