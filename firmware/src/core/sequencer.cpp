#include "sequencer.h"

#include <string.h>

namespace earth {

Sequencer::Sequencer(const Timings& t) : t_(t) {
  memset(rows_, kDark, sizeof rows_);
  memset(shown_, kDark, sizeof shown_);
}

void Sequencer::setReadings(const int8_t rows[kButtons][kTubes]) { memcpy(rows_, rows, sizeof rows_); }

void Sequencer::begin(bool cold, uint32_t now) {
  animating_ = true;
  animStart_ = now;
  idleMs_ = cold ? t_.idleAfterWakeMs : t_.idleAfterPressMs;
  walkBeats_ = 0;
}

bool Sequencer::inWalk(uint32_t now) const {
  return animating_ && now - animStart_ >= 14 * t_.sweepStepMs + idleMs_;
}

void Sequencer::press(int button, uint32_t now) {
  if (button < 0 || button >= kButtons) return;
  lamp_ = false;
  button_ = button;
  if (asleep_) { asleep_ = false; begin(true, now); return; }   // a press while asleep is a wake, for that button
  // During the sweep or the idle a press only changes where the walk goes. At rest or during the walk it starts again.
  if (!animating_ || inWalk(now)) begin(false, now);
}

void Sequencer::wake(uint32_t now) { asleep_ = false; lamp_ = false; begin(true, now); }

void Sequencer::sleep() { asleep_ = true; animating_ = false; lamp_ = false; }

void Sequencer::lampTest(uint32_t now) { asleep_ = false; animating_ = false; lamp_ = true; lampStart_ = now; }

bool Sequencer::atTarget() const {
  for (int i = 0; i < kTubes; i++)
    if (shown_[i] != rows_[button_][i]) return false;
  return true;
}

// One beat: every tube not at its reading moves one digit toward it. Going dark, or coming back from dark,
// happens in one beat. Stepping from what is shown, never from a formula, means a tube can't skip a digit.
void Sequencer::stepTowardTarget(uint32_t now) {
  const int8_t* target = rows_[button_];
  for (int i = 0; i < kTubes; i++) {
    int8_t g = target[i], s = shown_[i];
    if (s == g) continue;
    shown_[i] = (s == kDark || g == kDark) ? g : (int8_t)(s + (g > s ? 1 : -1));
  }
  lastStep_ = now;
  stepped_ = true;
}

void Sequencer::tick(uint32_t now) {
  if (asleep_) { phase_ = Phase::Asleep; return; }
  if (lamp_) {
    uint32_t d = (now - lampStart_) / t_.lampTestStepMs;
    if (d > 9) {
      lamp_ = false;
      memcpy(shown_, rows_[button_], sizeof shown_);   // straight back to the reading
    } else {
      phase_ = Phase::LampTest;
      memset(shown_, (int8_t)d, sizeof shown_);
      return;
    }
  }
  if (!animating_) {
    // Resting. New data walks in quietly: starting at once, one digit a beat, no sweep.
    phase_ = Phase::Rest;
    if (!atTarget() && (!stepped_ || now - lastStep_ >= t_.walkStepMs)) stepTowardTarget(now);
    return;
  }
  const uint32_t e = now - animStart_, step = t_.sweepStepMs, sweepEnd = 14 * step, idleEnd = sweepEnd + idleMs_;
  if (e < idleEnd) {
    phase_ = e < sweepEnd ? Phase::Sweep : Phase::Idle;
    int8_t d = e < 10 * step ? (int8_t)(e / step) : e < sweepEnd ? (int8_t)(8 - (e - 10 * step) / step) : 5;
    memset(shown_, d, sizeof shown_);   // every tube together, dark ones included
    return;
  }
  phase_ = Phase::Walk;
  // The first beat comes the moment the idle ends, then one a beat. A late tick never makes a tube skip:
  // it only ever moves one digit per beat.
  if (walkBeats_ == 0 || now - lastStep_ >= t_.walkStepMs) {
    walkBeats_++;
    stepTowardTarget(now);
  }
  if (atTarget()) animating_ = false;
}

}  // namespace earth
