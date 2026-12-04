// The only calls the controller makes to the tubes. Aaron's display modules sit behind this: one module per tube,
// each on its own keyed ribbon cable from the motherboard, its position set by the socket it plugs into.
// Tube numbers are in file order (LITHO, OCEAN, ATMOS, CRYO, CHEMO, CYCLO, ANTH, PALIN, SOLAR), 0 to 8.
// Which socket each tube is in is the driver's business.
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
  // "Tube N, show digit D, LED colour". Digit 0 to 9. An LED of 0,0,0 is off. The LED only ever carries the
  // reset colour; the controller owns it, and a module never sets it by itself.
  virtual void show(int tube, int digit, Rgb led) = 0;
  // "Tube N, blank, LED colour".
  virtual void blank(int tube, Rgb led) = 0;
  // Called once after each batch of changes. Everything since the last flush must take effect on all nine
  // tubes at the same moment: the sweep steps every tube together. How (a fast line, or a "now" command) is
  // the driver's choice.
  virtual void flush() {}
  // A module's report of a fault: a digit that didn't strike, or its supply failing. Returns false when there's
  // none waiting. What the board does about a fault isn't decided yet; for now it is logged.
  enum class Fault { NoStrike, Supply };
  virtual bool readFault(int& tube, int& digit, Fault& kind) { (void)tube; (void)digit; (void)kind; return false; }
};

}  // namespace earth
