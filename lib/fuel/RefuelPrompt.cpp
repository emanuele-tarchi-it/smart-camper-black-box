#include "RefuelPrompt.h"

const PromptSettings kDefaultPromptSettings = {80.0, 180000, 500.0, 20000.0, 2};

namespace {
const int32_t kHaltMmS = 833;    // 3 km/h
const int32_t kLeaveMmS = 2778;  // 10 km/h
}  // namespace

RefuelPrompt::RefuelPrompt(const PromptSettings& settings)
    : settings_(settings),
      stopped_(false),
      stoppedMs_(0),
      stopMoment_(),
      handled_(false),
      handledAt_(),
      asking_(false),
      reminder_(false),
      question_(),
      deferred_(false),
      deferredMoment_(),
      reminders_(0),
      hasLastYes_(false),
      lastYesMetres_(0),
      odometer_(0),
      position_() {}

void RefuelPrompt::defer() {
  // Si ricorda una domanda sola, la piu' recente. Le altre restano nel diario
  // come soste, e da li' si possono ancora trasformare in rifornimento.
  if (!reminder_) reminders_ = 0;
  deferredMoment_ = question_;
  deferred_ = reminders_ < settings_.maxReminders;
  asking_ = false;
  reminder_ = false;
}

void RefuelPrompt::update(const Input& in) {
  if (!in.gpsFresh) return;  // senza posizione non si decide nulla
  odometer_ = in.odometerMetres;
  position_ = in.position;

  if (handled_ && distanceMetres(handledAt_, in.position) > settings_.awayMetres) handled_ = false;

  if (in.speedMmS >= kLeaveMmS) {
    stopped_ = false;
    if (asking_) defer();  // ripartito senza rispondere: vale "dopo"
    return;
  }
  if (in.speedMmS >= kHaltMmS) {  // manovra: la sosta non e' ancora cominciata
    if (!asking_) stopped_ = false;
    return;
  }
  if (!stopped_) {
    stopped_ = true;
    stoppedMs_ = in.nowMs;
    stopMoment_ = in.moment;
    return;
  }
  if (asking_ || handled_ || in.nowMs - stoppedMs_ < settings_.minStopMs) return;

  const bool nearStation = in.stationMetres >= 0 && in.stationMetres <= settings_.nearMetres;
  const bool quiet = hasLastYes_ && in.odometerMetres - lastYesMetres_ < settings_.quietMetres;
  if (nearStation && !quiet) {
    asking_ = true;
    reminder_ = false;
    question_ = stopMoment_;  // l'inizio della sosta
  } else if (deferred_ && !nearStation) {
    asking_ = true;
    reminder_ = true;
    question_ = deferredMoment_;
    ++reminders_;
  } else {
    return;
  }
  handled_ = true;
  handledAt_ = in.position;
}

RefuelPrompt::Action RefuelPrompt::answer(Answer answer) {
  if (!asking_) return Action::None;
  if (answer == Answer::Later) {
    defer();
    return Action::None;
  }
  if (reminder_) deferred_ = false;
  asking_ = false;
  if (answer == Answer::No) {
    reminder_ = false;
    return Action::None;
  }
  if (!reminder_) {
    hasLastYes_ = true;
    lastYesMetres_ = odometer_;
  }
  reminder_ = false;
  return Action::SaveRefuel;
}

void RefuelPrompt::refuelSavedManually() {
  if (asking_ && !reminder_) asking_ = false;
  handled_ = true;
  handledAt_ = position_;
  hasLastYes_ = true;
  lastYesMetres_ = odometer_;
}
