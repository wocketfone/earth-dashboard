// The choreography: what each tube shows, moment by moment. A port of the emulator's choreographer
// (emulator/earth-dashboard-emulator.html), checked against the twelve recordings in docs/sequences/.
// Plain C++ with no Arduino calls. Times are milliseconds from any free-running clock; wrap-around is fine.
#pragma once
#include <stdint.h>

#include "frame.h"

namespace earth {

// Every timing is a setting, not a constant. These are the values in the brief.
struct Timings {
  uint32_t sweepStepMs = 220;        // 0 up to 9 and back to 5
  uint32_t walkStepMs = 700;         // one digit a beat toward the reading
  uint32_t idleAfterPressMs = 2000;  // hold at 5 after a button press
  uint32_t idleAfterWakeMs = 5000;   // hold at 5 after a wake, a power-up or a reset
  uint32_t lampTestStepMs = 1000;    // 0 to 9, a second a digit
};

enum class Phase { Rest, Sweep, Idle, Walk, LampTest, Asleep };

class Sequencer {
 public:
  explicit Sequencer(const Timings& t = Timings());

  // What each button's readings are: 1 to 9, kDark, or 0 (used only when contact is lost). May change at any time;
  // a resting tube then walks to its new reading one digit a beat, with no sweep.
  void setReadings(const int8_t rows[kButtons][kTubes]);

  void press(int button, uint32_t now);  // buttons 0 to 3
  void wake(uint32_t now);               // the full sequence with the long idle: motion, power-up, reset
  void sleep();
  void lampTest(uint32_t now);
  void tick(uint32_t now);               // call often; every 10 ms is plenty

  int8_t digit(int tube) const { return asleep_ ? kDark : shown_[tube]; }   // 0 to 9, or kDark
  bool asleep() const { return asleep_; }
  Phase phase() const { return phase_; }
  int button() const { return button_; }

 private:
  void begin(bool cold, uint32_t now);
  bool atTarget() const;
  void stepTowardTarget(uint32_t now);
  bool inWalk(uint32_t now) const;

  Timings t_;
  int8_t rows_[kButtons][kTubes];
  int8_t shown_[kTubes];
  int button_ = 0;
  bool asleep_ = false;
  bool animating_ = false;
  uint32_t animStart_ = 0, idleMs_ = 0, walkBeats_ = 0;
  bool lamp_ = false;
  uint32_t lampStart_ = 0;
  bool stepped_ = false;   // a beat has happened, so lastStep_ means something
  uint32_t lastStep_ = 0;
  Phase phase_ = Phase::Rest;
};

}  // namespace earth
