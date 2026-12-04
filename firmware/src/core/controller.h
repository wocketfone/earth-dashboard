// The board's rules from docs/firmware-brief.md, apart from the radio, the flash and the pins: which file to
// fetch, what to do with it, the reset, losing contact, and keeping the tubes in step with the sequencer.
// Plain C++ with no Arduino calls, so the desktop tests drive exactly this code.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "display.h"
#include "frame.h"
#include "sequencer.h"

namespace earth {

// Where the last good frame and the scale number live, so they survive a power cut.
class Store {
 public:
  virtual ~Store() {}
  virtual uint32_t loadEra() = 0;
  virtual void saveEra(uint32_t era) = 0;
  virtual size_t loadFrame(uint32_t era, char* buf, size_t cap) = 0;   // 0 if there's none
  virtual void saveFrame(uint32_t era, const char* text, size_t len) = 0;
};

struct Settings {
  Timings timings;
  uint32_t lostContactAfterS = 24 * 3600;   // no good fetch for this long, and every tube walks to 0
  uint32_t fileOldAfterS = 26 * 3600;       // or a file made this long before the server's clock: the job has stopped
  bool checkFileAge = true;                 // the second check is off for the bench test files, which have fixed dates
};

class Controller {
 public:
  Controller(Display& display, Store& store, const Settings& settings);

  // Power-up: show the last good frame from flash, with the wake sequence, before WiFi is back.
  void begin(uint32_t now);

  // Which scale's file to fetch, frame-<era>.json. When wantNext() is true, also fetch frame-<era+1>.json,
  // so the covered button has somewhere to go.
  uint32_t era() const { return era_; }
  bool wantNext() const { return have_ && cur_.ready && !haveNext_; }
  uint32_t pollSeconds() const;

  // A fetch came back 200 with this text. `serverTime` is the HTTP Date header in seconds since 1970, or 0.
  // Returns nullptr if the file was used (or was the same as before), or why it was refused.
  const char* onFetched(uint32_t era, const char* text, size_t len, uint32_t now, int64_t serverTime);

  // People.
  void press(int button, uint32_t now) { seq_.press(button, now); }   // buttons 0 to 3
  void lampTest(uint32_t now) { seq_.lampTest(now); }
  void wake(uint32_t now) { if (seq_.asleep()) seq_.wake(now); }
  void sleep() { seq_.sleep(); }
  bool coveredPress(uint32_t now);   // true if it moved to the next scale

  // Call often. Runs the sequencer and sends any change to the display.
  void tick(uint32_t now);

  bool resetLampLit() const { return have_ && cur_.ready && haveNext_ && !seq_.asleep(); }
  bool lostContact() const { return lost_; }
  bool hasData() const { return have_; }
  const Frame& frame() const { return cur_; }
  const Sequencer& sequencer() const { return seq_; }

 private:
  void applyReadings();
  Rgb glowColour() const;

  Display& display_;
  Store& store_;
  Settings settings_;
  Sequencer seq_;
  uint32_t era_ = 0;
  bool have_ = false;
  Frame cur_;
  bool haveNext_ = false;
  Frame next_;
  char nextText_[kMaxFrameBytes];
  size_t nextLen_ = 0;
  uint32_t lastGood_ = 0;   // when fresh data last arrived (or power-up)
  bool fileOld_ = false;    // the server's clock says the file is older than fileOldAfterS
  bool silent_ = false;    // no good fetch for lostContactAfterS; latched, and cleared only by a good fetch
  bool lost_ = false;
  bool sentAny_ = false;
  int8_t sentDigit_[kTubes];
  Rgb sentLed_[kTubes];
};

}  // namespace earth
