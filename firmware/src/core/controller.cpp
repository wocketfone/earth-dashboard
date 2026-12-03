#include "controller.h"

#include <stdlib.h>
#include <string.h>

namespace earth {

Controller::Controller(Display& display, Store& store, const Settings& settings)
    : display_(display), store_(store), settings_(settings), seq_(settings.timings) {}

void Controller::begin(uint32_t now) {
  era_ = store_.loadEra();
  lastGood_ = now;   // the clock for losing contact starts at power-up
  static char buf[kMaxFrameBytes];
  size_t n = store_.loadFrame(era_, buf, sizeof buf);
  Frame f;
  if (n && !parseFrame(buf, n, f)) {
    cur_ = f;
    have_ = true;
    applyReadings();
    seq_.wake(now);
  }
  // With nothing in flash the tubes stay dark until the first good fetch.
}

uint32_t Controller::pollSeconds() const {
  if (!have_) return 60;
  uint64_t p = cur_.poll;
  if (p > 7 * 86400) p = 7 * 86400;   // a typo in the file can't put the board to sleep for years
  return (uint32_t)p;
}

const char* Controller::onFetched(uint32_t era, const char* text, size_t len, uint32_t now, int64_t serverTime) {
  Frame f;
  const char* why = parseFrame(text, len, f);
  if (why) return why;
  if (era == era_ + 1) {
    if (have_ && cur_.ready && len <= sizeof nextText_) {
      next_ = f;
      memcpy(nextText_, text, len);
      nextLen_ = len;
      haveNext_ = true;
    }
    return nullptr;
  }
  if (era != era_) return "it's for a scale the board has left";
  lastGood_ = now;
  silent_ = false;
  fileOld_ = settings_.checkFileAge && serverTime > 0 && serverTime - f.made > (int64_t)settings_.lostContactAfterS;
  if (have_ && f.seq == cur_.seq) return nullptr;   // nothing has changed
  bool first = !have_;
  if (cur_.ready && !f.ready) haveNext_ = false;
  cur_ = f;
  have_ = true;
  store_.saveFrame(era_, text, len);
  applyReadings();
  if (first) seq_.wake(now);   // the very first readings get the full sequence
  return nullptr;
}

bool Controller::coveredPress(uint32_t now) {
  if (!(have_ && cur_.ready && haveNext_)) return false;   // the lamp isn't lit: nothing happens
  era_++;
  store_.saveEra(era_);
  store_.saveFrame(era_, nextText_, nextLen_);
  cur_ = next_;
  haveNext_ = false;
  applyReadings();
  seq_.wake(now);
  return true;
}

void Controller::applyReadings() {
  int8_t rows[kButtons][kTubes];
  if (lost_) memset(rows, 0, sizeof rows);   // 0 is never a reading, so it can only mean "no contact"
  else memcpy(rows, cur_.d, sizeof rows);
  seq_.setReadings(rows);
}

Rgb Controller::glowColour() const {
  Rgb c;
  if (!have_ || strlen(cur_.glow) != 6) return c;
  unsigned long v = strtoul(cur_.glow, nullptr, 16);
  c.r = (v >> 16) & 0xFF;
  c.g = (v >> 8) & 0xFF;
  c.b = v & 0xFF;
  return c;
}

void Controller::tick(uint32_t now) {
  // Losing contact is latched while the gap is still small, so the millisecond clock wrapping after 49 days
  // can't make old data look fresh.
  if (have_ && !silent_ && now - lastGood_ > settings_.lostContactAfterS * 1000UL) silent_ = true;
  bool lost = have_ && (fileOld_ || silent_);
  if (lost != lost_) { lost_ = lost; applyReadings(); }
  seq_.tick(now);

  Rgb glow = seq_.asleep() ? Rgb() : glowColour();
  bool changed = false;
  for (int i = 0; i < kTubes; i++) {
    int8_t d = seq_.digit(i);
    if (sentAny_ && d == sentDigit_[i] && glow == sentLed_[i]) continue;
    if (d == kDark) display_.blank(i, glow);
    else display_.show(i, d, glow);
    sentDigit_[i] = d;
    sentLed_[i] = glow;
    changed = true;
  }
  sentAny_ = true;
  if (changed) display_.flush();
}

}  // namespace earth
