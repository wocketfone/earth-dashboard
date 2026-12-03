// The frame file: the one small JSON file the board fetches. See docs/firmware-brief.md.
// Plain C++ with no Arduino calls, so the same code runs on the ESP32 and in the desktop tests.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace earth {

constexpr int kTubes = 9;        // file order: LITHO, OCEAN, ATMOS, CRYO, CHEMO, CYCLO, ANTH, PALIN, SOLAR
constexpr int kButtons = 4;
constexpr int8_t kDark = -1;     // "-" in the file: a tube with no reading
constexpr size_t kMaxFrameBytes = 2048;   // the file is under 300 bytes; anything past this is refused

struct Frame {
  uint64_t seq = 0;
  uint64_t poll = 0;             // seconds
  uint64_t era = 0;
  bool ready = false;            // a newer scale is waiting behind the covered button
  char glow[7] = "";             // "" or six hex characters, as written in the file
  int64_t made = 0;              // seconds since 1970, UTC
  int8_t d[kButtons][kTubes];    // 1 to 9, or kDark
  // "slow" is checked but not used: the marker lamps were dropped.
};

// Runs every check in the brief. Returns nullptr if the file passes, or a short reason it was refused.
// A refused file must be thrown away whole; `out` is only written when the file passes.
const char* parseFrame(const char* text, size_t len, Frame& out);

// "2026-11-15T12:00:00.000Z" and the other ISO 8601 forms JavaScript's Date.parse takes. No offset means UTC.
bool parseIsoTime(const char* s, size_t n, int64_t& out);

// An HTTP Date header, "Wed, 03 Dec 2026 21:03:04 GMT".
bool parseHttpDate(const char* s, int64_t& out);

}  // namespace earth
