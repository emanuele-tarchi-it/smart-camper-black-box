// Contachilometri stimato: valore iniziale messo a mano, metri dal GPS, e un
// fattore che si adatta al contachilometri del cruscotto a ogni correzione.
#pragma once
#include <stddef.h>
#include <stdint.h>

class Odometer {
 public:
  enum class Correction : uint8_t {
    Started,      // primo valore inserito
    Learned,      // valore corretto e fattore aggiornato
    ValueOnly,    // valore corretto; tratto troppo corto per imparare
    Implausible   // valore corretto; scarto troppo grande per imparare
  };
  static const size_t kStoredSize = 28;

  Odometer() : started_(false), baseMetres_(0), gpsMetres_(0), factor_(1.0), learnedMetres_(0) {}

  bool started() const { return started_; }
  void addGpsMetres(double metres);
  double metres() const { return baseMetres_ + gpsMetres_ * factor_; }
  double factor() const { return factor_; }
  Correction correct(double realMetres);

  // Formato fisso con versione e controllo: un salvataggio rovinato viene
  // rifiutato, non interpretato.
  void store(uint8_t (&out)[kStoredSize]) const;
  bool load(const uint8_t* data, size_t size);

 private:
  bool started_;
  double baseMetres_;
  double gpsMetres_;  // dall'ultimo valore inserito a mano
  double factor_;
  double learnedMetres_;
};
