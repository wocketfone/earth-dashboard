// Settings for the Earth Dashboard controller. Everything a builder might change is here.
#pragma once
#include <stdint.h>

// ---- The file ---------------------------------------------------------------------------------------------
// %u is the scale number kept in flash: frame-0.json, then frame-1.json after the first reset.
#define FRAME_URL "https://raw.githubusercontent.com/wocketfone/earth-dashboard/main/public/frame-%u.json"
// For the bench, point at a test file instead, for example:
//   "https://raw.githubusercontent.com/wocketfone/earth-dashboard/main/public/test/spread.json"
//   "https://raw.githubusercontent.com/wocketfone/earth-dashboard/main/public/test/reset/frame-%u.json"
// Any address with /public/test/ in it switches off the file-age check, because the test files have fixed dates.

#define FETCH_TIMEOUT_MS 15000
#define RETRY_FIRST_S 60            // after a failed fetch, try again in a minute, then 2, 4, 8 … up to "poll"

// ---- Timings (the brief's values; settings, not constants) --------------------------------------------------
#define SWEEP_STEP_MS 220
#define WALK_STEP_MS 700
#define IDLE_AFTER_PRESS_MS 2000
#define IDLE_AFTER_WAKE_MS 5000
#define LAMP_TEST_STEP_MS 1000
#define LAMP_TEST_HOLD_MS 3000      // hold any of the four buttons this long for the lamp test
#define LOST_CONTACT_AFTER_S (24UL * 3600)   // no good fetch for a day: every tube walks to 0
#define FILE_OLD_AFTER_S (26UL * 3600)       // or the file was made over 26 hours ago by the server's clock: the job that
                                             // writes it has stopped (it rewrites the file at least every 20 hours)
#define SLEEP_AFTER_MS (10UL * 60 * 1000)    // nobody seen for ten minutes: everything goes dark

// ---- Pins, for an ESP32-WROOM-32 DevKitC. A proposal: Aaron's board decides. --------------------------------
// Avoids the strapping pins (0, 2, 5, 12, 15) and the flash pins (6 to 11).
static const uint8_t BUTTON_PINS[4] = {32, 33, 25, 26};   // buttons 1 to 4, to ground, internal pull-ups
#define COVERED_BUTTON_PIN 27                             // the covered reset button, to ground
#define RESET_LAMP_PIN 13                                 // high lights the lamp beside it (through a transistor)
#define MOTION_PIN 34                                     // PIR output, high when someone's there. -1 if none fitted
#define DISPLAY_TX_PIN 17                                 // serial out to the first display module
#define DISPLAY_RX_PIN 16                                 // serial back from the modules (strike sensing, later)
#define DISPLAY_BAUD 115200
#define DEBOUNCE_MS 30
