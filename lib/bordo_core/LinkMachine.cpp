#include "LinkMachine.h"

void LinkMachine::fail() {
  if (failures_ < UINT16_MAX) ++failures_;
  waitMs_ = backoff_.nextMs();
  step_ = Step::Wait;
}

void LinkMachine::onScanned(bool found) {
  if (step_ != Step::Scan) return;
  if (found) {
    step_ = Step::Connect;
  } else {
    fail();
  }
}

void LinkMachine::onConnected(bool ok) {
  if (step_ != Step::Connect) return;
  if (ok) {
    step_ = Step::Read;
  } else {
    fail();
  }
}

void LinkMachine::onData() {
  if (step_ != Step::Read) return;
  // Solo un dato valido dimostra che il collegamento funziona: una connessione
  // muta deve continuare ad allungare le attese.
  failures_ = 0;
  backoff_.reset();
}

void LinkMachine::onLinkEnded() {
  if (step_ == Step::Read) fail();
}

void LinkMachine::onWaited() {
  if (step_ == Step::Wait) step_ = Step::Scan;
}
