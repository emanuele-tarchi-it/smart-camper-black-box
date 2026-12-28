// Unisce sosta, file dei distributori e domanda. Il file si legge una volta per
// sosta, e solo quando la risposta serve davvero.
#pragma once
#include "RefuelPrompt.h"
#include "StationFinder.h"

class RefuelWatch {
 public:
  explicit RefuelWatch(StationFinder& finder)
      : finder_(finder), prompt_(), diary_(0), searched_(false), searchedHaltMs_(0), metres_(-1) {}
  // Da chiamare a ogni giro, dopo MotionTracker. diary: 0 = nessun diario attivo,
  // altrimenti cambia a ogni diario nuovo. Cio' che e' successo prima di un'attivazione
  // non si chiede, nemmeno dopo.
  void update(uint32_t nowMs, const MotionTracker& motion, const Moment& now, double drivenMetres, uint32_t diary);
  RefuelPrompt& prompt() { return prompt_; }
  const RefuelPrompt& prompt() const { return prompt_; }

 private:
  StationFinder& finder_;
  RefuelPrompt prompt_;
  uint32_t diary_;
  bool searched_;           // per la sosta iniziata a searchedHaltMs_
  uint32_t searchedHaltMs_;
  double metres_;
};
