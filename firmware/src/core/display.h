// The only calls the controller makes to the tubes. Aaron's display modules sit behind this.
// Tube numbers are in file order (LITHO, OCEAN, ATMOS, CRYO, CHEMO, CYCLO, ANTH, PALIN, SOLAR), 0 to 8.
// Where each tube sits on the panel, and so its place on the module chain, is the driver's business.
#pragma once
#include <stdint.h>

namespace earth {

struct Rgb {
  uint8_t r = 0, g = 0, b = 0;
  bool operator==(const Rgb& o) const { return r == o.r && g == o.g && b == o.b; }
  bool operator!=(const Rgb& o) const { return !(*this == o); }
};

class Display {
 public:
  virtual ~Display() {}
  // "Tube N, show digit D, LED colour". Digit 0 to 9. An LED of 0,0,0 is off.
  virtual void show(int tube, int digit, Rgb led) = 0;
  // "Tube N, blank, LED colour".
  virtual void blank(int tube, Rgb led) = 0;
  // Called once after each batch of changes, for a driver that sends the whole chain at once.
  virtual void flush() {}
  // To come, once the module message format is settled: a report from a module that a digit didn't strike.
};

}  // namespace earth
