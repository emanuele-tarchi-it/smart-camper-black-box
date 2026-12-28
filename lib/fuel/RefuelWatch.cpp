#include "RefuelWatch.h"

void RefuelWatch::update(uint32_t nowMs, const MotionTracker& motion, const Moment& now, double drivenMetres,
                         uint32_t diary) {
  if (diary != diary_) {
    diary_ = diary;
    prompt_ = RefuelPrompt();
    searched_ = false;
  }
  if (diary == 0) return;
  if (motion.state() == Motion::Driving || motion.haltMs() != searchedHaltMs_) searched_ = false;
  RefuelPrompt::Input in = {nowMs, now, -1, drivenMetres};
  if (!searched_ && prompt_.needsStation(motion, in)) {
    metres_ = finder_.nearestMetres(motion.haltPoint(), kDefaultPromptSettings.nearMetres);
    searched_ = true;
    searchedHaltMs_ = motion.haltMs();
  }
  if (searched_) in.stationMetres = metres_;
  prompt_.update(motion, in);
}
