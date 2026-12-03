// A stand-in display driver: it prints each call on the USB serial port. It lets the whole controller run on a
// bare ESP32 before the modules exist. Aaron's module driver replaces it, behind the same two calls.
#pragma once
#include <Arduino.h>

#include "core/display.h"

class LogDisplay : public earth::Display {
 public:
  void show(int tube, int digit, earth::Rgb led) override { line(tube, '0' + digit, led); }
  void blank(int tube, earth::Rgb led) override { line(tube, '-', led); }
  // One line per change, in file order: LITHO OCEAN ATMOS CRYO CHEMO CYCLO ANTH PALIN SOLAR.
  void flush() override {
    Serial.printf("[%8lu] tubes %s\n", (unsigned long)millis(), now_);
  }

 private:
  void line(int tube, char c, earth::Rgb led) {
    now_[tube] = c;
    now_[earth::kTubes] = 0;
    if (led != led_) { led_ = led; Serial.printf("[%8lu] base LEDs %02X%02X%02X\n", (unsigned long)millis(), led.r, led.g, led.b); }
  }
  char now_[earth::kTubes + 1] = "---------";
  earth::Rgb led_;
};
