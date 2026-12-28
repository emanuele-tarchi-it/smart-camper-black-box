// Quando chiedere "Hai fatto rifornimento?" e quando tacere.
// Le soste le decide MotionTracker, lo stesso stato di odometro e diario: qui non
// ci sono regole sulla velocita'.
// Regole: docs/m4-fuel-stations.md
#pragma once
#include <stdint.h>

#include "DiaryWriter.h"
#include "MotionTracker.h"

struct PromptSettings {
  double nearMetres;        // distanza massima dal distributore
  uint32_t minStopMs;       // sosta minima
  double awayMetres;        // quanto allontanarsi per considerare chiusa la sosta
  double quietMetres;       // dopo un "si'", strada da fare prima di richiedere
  uint8_t maxReminders;     // quante volte ripresentare un "dopo"
  uint32_t maxAskMs;        // senza risposta: vale "dopo" e lo schermo torna libero
};
extern const PromptSettings kDefaultPromptSettings;

class RefuelPrompt {
 public:
  enum class Answer : uint8_t { Yes, No, Later };
  enum class Action : uint8_t { None, SaveRefuel };  // SaveRefuel: con questionMoment()

  struct Input {
    uint32_t nowMs;
    Moment now;             // hasPosition = segnale presente in questo istante
    double stationMetres;   // dal punto della sosta, motion.haltPoint(); -1 = nessuno vicino
    double drivenMetres;    // dall'accensione: non cambia se si corregge l'odometro
  };

  explicit RefuelPrompt(const PromptSettings& settings = kDefaultPromptSettings);
  // Da chiamare a ogni giro, dopo MotionTracker.
  void update(const MotionTracker& motion, const Input& input);
  // Vero se il prossimo update() usera' stationMetres: solo allora serve cercare.
  bool needsStation(const MotionTracker& motion, const Input& input) const;
  // Vero se c'e' una domanda da mostrare. Mai in movimento, nemmeno possibile.
  bool asking() const { return open_ && !moving_; }
  bool isReminder() const { return reminder_; }
  const Moment& questionMoment() const { return question_; }
  Action answer(Answer answer);
  // Rifornimento inserito a mano: per questa sosta non serve piu' chiedere.
  void refuelSavedManually();
  bool hasDeferred() const { return deferred_; }

 private:
  void defer();
  PromptSettings settings_;
  bool drove_;              // ha viaggiato da quando e' acceso: la sosta e' vera
  bool moving_;
  bool handled_;            // sosta gia' trattata
  GeoPoint handledAt_;
  bool open_;
  uint32_t openedMs_;
  bool reminder_;
  Moment question_;
  bool deferred_;
  Moment deferredMoment_;   // distinto dalla domanda in corso
  uint8_t reminders_;
  bool hasLastYes_;
  double lastYesMetres_;
  double driven_;
  GeoPoint position_;       // della sosta, o l'ultima conosciuta
};
