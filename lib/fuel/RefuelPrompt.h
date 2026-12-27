// Quando chiedere "Hai fatto rifornimento?" e quando tacere.
// PROTOTIPO: il firmware non lo usa ancora. Regole: docs/m4-fuel-stations.md
#pragma once
#include <stdint.h>

#include "DiaryWriter.h"

struct PromptSettings {
  double nearMetres;        // distanza massima dal distributore
  uint32_t minStopMs;       // sosta minima
  double awayMetres;        // quanto allontanarsi per considerare chiusa la sosta
  double quietMetres;       // dopo un "si'", strada da fare prima di richiedere
  uint8_t maxReminders;     // quante volte ripresentare un "dopo"
};
extern const PromptSettings kDefaultPromptSettings;

class RefuelPrompt {
 public:
  enum class Answer : uint8_t { Yes, No, Later };
  enum class Action : uint8_t { None, SaveRefuel };  // SaveRefuel: con questionMoment()

  struct Input {
    uint32_t nowMs;
    bool gpsFresh;
    int32_t speedMmS;
    GeoPoint position;
    double stationMetres;   // -1 = nessun distributore vicino
    double odometerMetres;
    Moment moment;
  };

  explicit RefuelPrompt(const PromptSettings& settings = kDefaultPromptSettings);
  void update(const Input& input);
  // Vero finche' c'e' una domanda aperta. Resta aperta alla ripartenza solo
  // come promemoria: in marcia non si mostra nulla.
  bool asking() const { return asking_; }
  bool isReminder() const { return reminder_; }
  const Moment& questionMoment() const { return question_; }
  Action answer(Answer answer);
  // Rifornimento inserito a mano: per questa sosta non serve piu' chiedere.
  void refuelSavedManually();
  bool hasDeferred() const { return deferred_; }

 private:
  void defer();
  PromptSettings settings_;
  bool stopped_;
  uint32_t stoppedMs_;
  Moment stopMoment_;
  bool handled_;            // sosta gia' trattata
  GeoPoint handledAt_;
  bool asking_;
  bool reminder_;
  Moment question_;
  bool deferred_;
  Moment deferredMoment_;   // distinto dalla domanda in corso
  uint8_t reminders_;
  bool hasLastYes_;
  double lastYesMetres_;
  double odometer_;
  GeoPoint position_;
};
