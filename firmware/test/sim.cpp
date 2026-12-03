// A bench simulator for the controller: the same core code as the ESP32, driven from a script on stdin.
// Built and run by run-tests.js; also handy by hand:   make && ./sim < script.txt
//
// Commands, one per line:
//   check <file>               say whether a frame file passes the board's checks
//   store <era> <file>         put a frame in flash before power-up
//   begin                      power up
//   fetch <era> <file>         a fetch of frame-<era>.json came back with this file
//   fetchjson <era> <json>     the same, with the file written inline
//   servertime <iso>           the server's clock for the following fetches (default: unknown)
//   press <1-4> | lamp | covered | leave | arrive
//   advance <ms>               let time pass, ticking every 10 ms; prints each change
// Each change prints:  @<ms> show=<nine> era=<n> glow=<hex> ready=<0|1> asleep=<0|1> lost=<0|1>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <string>

#include "../src/core/controller.h"

using namespace earth;

struct MemStore : Store {
  uint32_t era = 0;
  std::map<uint32_t, std::string> frames;
  uint32_t loadEra() override { return era; }
  void saveEra(uint32_t e) override { era = e; }
  size_t loadFrame(uint32_t e, char* buf, size_t cap) override {
    auto it = frames.find(e);
    if (it == frames.end() || it->second.size() > cap) return 0;
    memcpy(buf, it->second.data(), it->second.size());
    return it->second.size();
  }
  void saveFrame(uint32_t e, const char* t, size_t n) override { frames[e] = std::string(t, n); }
};

struct NullDisplay : Display {
  int calls = 0;
  void show(int, int, Rgb) override { calls++; }
  void blank(int, Rgb) override { calls++; }
};

static std::string slurp(const char* path) {
  FILE* f = fopen(path, "rb");
  if (!f) return std::string();
  std::string s;
  char buf[4096];
  size_t n;
  while ((n = fread(buf, 1, sizeof buf, f)) > 0) s.append(buf, n);
  fclose(f);
  return s;
}

int main(int argc, char** argv) {
  Settings settings;
  if (argc > 1 && strcmp(argv[1], "--bench") == 0) settings.checkFileAge = false;
  MemStore store;
  NullDisplay display;
  Controller c(display, store, settings);
  uint32_t now = 0, start = 0;
  int64_t serverTime = 0;
  std::string last;
  auto state = [&]() {
    char s[160], show[kTubes + 1];
    for (int i = 0; i < kTubes; i++) {
      int d = c.sequencer().digit(i);
      show[i] = d == kDark ? '-' : (char)('0' + d);
    }
    show[kTubes] = 0;
    snprintf(s, sizeof s, "show=%s era=%u glow=%s ready=%d asleep=%d lost=%d", show, (unsigned)c.era(), c.hasData() ? c.frame().glow : "",
             c.resetLampLit() ? 1 : 0, c.sequencer().asleep() ? 1 : 0, c.lostContact() ? 1 : 0);
    return std::string(s);
  };
  auto report = [&]() {
    std::string s = state();
    if (s != last) { printf("@%u %s\n", (unsigned)(now - start), s.c_str()); last = s; }
  };
  char line[8192];
  while (fgets(line, sizeof line, stdin)) {
    line[strcspn(line, "\r\n")] = 0;
    char cmd[32] = "";
    int used = 0;
    if (sscanf(line, "%31s %n", cmd, &used) < 1 || cmd[0] == '#') continue;
    const char* rest = line + used;
    if (!strcmp(cmd, "check")) {
      std::string t = slurp(rest);
      Frame f;
      const char* why = parseFrame(t.data(), t.size(), f);
      printf(why ? "reject %s\n" : "accept\n", why);
    } else if (!strcmp(cmd, "store")) {
      unsigned e; char path[1024];
      sscanf(rest, "%u %1023s", &e, path);
      store.frames[e] = slurp(path);
    } else if (!strcmp(cmd, "storeera")) {
      store.era = (uint32_t)atoi(rest);
    } else if (!strcmp(cmd, "begin")) {
      c.begin(now); c.tick(now); last = state(); start = now;
      printf("@0 %s\n", last.c_str());
    } else if (!strcmp(cmd, "mark")) {
      start = now; last = state(); printf("mark\n@0 %s\n", last.c_str());
    } else if (!strcmp(cmd, "fetch") || !strcmp(cmd, "fetchjson")) {
      unsigned e; int n = 0;
      sscanf(rest, "%u %n", &e, &n);
      std::string t = !strcmp(cmd, "fetch") ? slurp(rest + n) : std::string(rest + n);
      const char* why = c.onFetched(e, t.data(), t.size(), now, serverTime);
      if (why) printf("refused %s\n", why);
    } else if (!strcmp(cmd, "servertime")) {
      parseIsoTime(rest, strlen(rest), serverTime);
    } else if (!strcmp(cmd, "press")) { c.press(atoi(rest) - 1, now);
    } else if (!strcmp(cmd, "lamp")) { c.lampTest(now);
    } else if (!strcmp(cmd, "covered")) { c.coveredPress(now);
    } else if (!strcmp(cmd, "leave")) { c.sleep();
    } else if (!strcmp(cmd, "arrive")) { c.wake(now);
    } else if (!strcmp(cmd, "advance")) {
      long ms = atol(rest);
      for (long k = 0; k < ms; k += 10) { now += 10; c.tick(now); report(); }
    } else {
      fprintf(stderr, "unknown command: %s\n", line);
      return 2;
    }
    fflush(stdout);
  }
  return 0;
}
