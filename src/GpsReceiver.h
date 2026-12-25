// Modulo GPS su UART2, in sola ricezione. Il pin di trasmissione non viene
// nemmeno configurato: SCBB non cambia le impostazioni del modulo.
#pragma once
#include <Arduino.h>

#include "GpsView.h"
#include "Nmea.h"
#include "TrackFilter.h"

class GpsReceiver {
 public:
  GpsReceiver();
  void begin();
  // Legge cio' che e' arrivato, senza attendere. Restituisce i metri percorsi.
  double poll();
  void fill(GpsView& view) const;
  bool moving() const { return filter_.moving(); }

 private:
  void logStatus();
  NmeaParser parser_;
  TrackFilter filter_;
  bool enabled_;
  uint8_t baudIndex_;
  uint32_t lastValidMs_;
  bool everValid_;
  bool everFixed_;
  uint32_t fixMs_;
  uint32_t lastLogMs_;
  uint32_t badSentences_;
};
