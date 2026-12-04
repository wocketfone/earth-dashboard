// Earth Dashboard controller for the ESP32 (Arduino framework).
// The rules live in src/core/ and are tested on a desktop (test/run-tests.js). This file is only the
// hardware around them: WiFi and HTTPS, flash, the five buttons, the motion sensor and the reset lamp.
#include <Arduino.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

#include <algorithm>
#include <atomic>

#include "config.h"
#include "core/controller.h"
#include "log_display.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#warning "No secrets.h: copy secrets.example.h to secrets.h and fill in the WiFi. Building with placeholders."
#include "secrets.example.h"
#endif

using namespace earth;

// ---------- Flash ----------
class FlashStore : public Store {
 public:
  void begin() { prefs_.begin("earth", false); }
  uint32_t loadEra() override { return prefs_.getUInt("era", 0); }
  void saveEra(uint32_t era) override { prefs_.putUInt("era", era); }
  size_t loadFrame(uint32_t era, char* buf, size_t cap) override {
    char key[12];
    snprintf(key, sizeof key, "frame%u", (unsigned)era);
    size_t n = prefs_.getBytesLength(key);
    if (n == 0 || n > cap) return 0;
    return prefs_.getBytes(key, buf, n);
  }
  // Written only when "seq" changes, about once a day, so flash wear is no concern.
  void saveFrame(uint32_t era, const char* text, size_t len) override {
    char key[12];
    snprintf(key, sizeof key, "frame%u", (unsigned)era);
    prefs_.putBytes(key, text, len);
  }

 private:
  Preferences prefs_;
};

// ---------- Fetching, on its own task so a slow server never stalls the tubes ----------
// The main loop asks for a file; the fetch task gets it and hands the answer back. Only one fetch at a time.
struct Fetch {
  std::atomic<int> state{0};   // 0 idle, 1 asked, 2 answered
  uint32_t era = 0;
  char url[256];
  int status = 0;              // HTTP status, or a negative HTTPClient error
  size_t len = 0;
  bool tooBig = false;
  int64_t serverTime = 0;
  char body[kMaxFrameBytes];
};
static Fetch fetch;

// A Stream that fills a fixed buffer, so a web page where the file should be can't run the board out of memory.
class BufferStream : public Stream {
 public:
  BufferStream(char* buf, size_t cap) : buf_(buf), cap_(cap) {}
  size_t write(uint8_t c) override {
    if (len_ < cap_) { buf_[len_++] = (char)c; return 1; }
    over_ = true;
    return 1;
  }
  size_t write(const uint8_t* p, size_t n) override { for (size_t i = 0; i < n; i++) write(p[i]); return n; }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
  size_t length() const { return len_; }
  bool over() const { return over_; }

 private:
  char* buf_;
  size_t cap_, len_ = 0;
  bool over_ = false;
};

static void fetchTask(void*) {
  for (;;) {
    if (fetch.state.load() != 1) { vTaskDelay(pdMS_TO_TICKS(50)); continue; }
    fetch.status = 0;
    fetch.len = 0;
    fetch.tooBig = false;
    fetch.serverTime = 0;
    if (WiFi.status() == WL_CONNECTED) {
      // The file is public and every byte is checked before it's used, so the server's certificate isn't
      // verified. That way the board can't be stranded, years from now, by a certificate it doesn't know.
      WiFiClientSecure client;
      client.setInsecure();
      HTTPClient http;
      http.setTimeout(FETCH_TIMEOUT_MS);
      http.setConnectTimeout(FETCH_TIMEOUT_MS);
      http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
      http.setUserAgent("EarthDashboard/1");
      static const char* keep[] = {"Date"};
      http.collectHeaders(keep, 1);
      if (http.begin(client, fetch.url)) {
        fetch.status = http.GET();
        if (fetch.status == 200) {
          BufferStream out(fetch.body, sizeof fetch.body);
          http.writeToStream(&out);
          fetch.len = out.length();
          fetch.tooBig = out.over();
          parseHttpDate(http.header("Date").c_str(), fetch.serverTime);
        }
        http.end();
      }
    }
    fetch.state.store(2);
  }
}

// ---------- Buttons ----------
struct Button {
  uint8_t pin;
  bool stable = false, raw = false, held = false;
  uint32_t changed = 0, downAt = 0;
};
static Button buttons[5];   // 0 to 3 are buttons 1 to 4; 4 is the covered button

// True on the moment a button goes down. `longHold` turns true once, when it has been held LAMP_TEST_HOLD_MS.
static bool pressed(Button& b, uint32_t now, bool& longHold) {
  longHold = false;
  bool raw = digitalRead(b.pin) == LOW;
  if (raw != b.raw) { b.raw = raw; b.changed = now; }
  if (b.stable != b.raw && now - b.changed >= DEBOUNCE_MS) {
    b.stable = b.raw;
    if (b.stable) { b.downAt = now; b.held = false; return true; }
  }
  if (b.stable && !b.held && now - b.downAt >= LAMP_TEST_HOLD_MS) { b.held = true; longHold = true; }
  return false;
}

// ---------- The controller ----------
static LogDisplay display;   // stand-in until the module driver exists
static FlashStore store;
static Settings settings;
static Controller* controller;
static uint32_t lastSeen = 0;
// Two timers: one for the board's own scale, one for the next scale's file while the reset lamp is due.
static uint32_t ownAt = 0, ownRetryS = RETRY_FIRST_S, nextAt = 0, nextRetryS = RETRY_FIRST_S;

static void askFor(uint32_t era) {
  static uint32_t bust = 0;
  char base[200];
  snprintf(base, sizeof base, FRAME_URL, (unsigned)era);
  // A changing query keeps any cache along the way from handing back an old copy.
  snprintf(fetch.url, sizeof fetch.url, "%s?t=%lu", base, (unsigned long)(millis() / 1000 + bust++));
  fetch.era = era;
  fetch.state.store(1);
}

void setup() {
  Serial.begin(115200);
  Serial.println("\nEarth Dashboard controller");
  for (int i = 0; i < 4; i++) buttons[i].pin = BUTTON_PINS[i];
  buttons[4].pin = COVERED_BUTTON_PIN;
  for (auto& b : buttons) pinMode(b.pin, INPUT_PULLUP);
  pinMode(RESET_LAMP_PIN, OUTPUT);
  digitalWrite(RESET_LAMP_PIN, LOW);
  if (MOTION_PIN >= 0) pinMode(MOTION_PIN, INPUT);

  settings.timings.sweepStepMs = SWEEP_STEP_MS;
  settings.timings.walkStepMs = WALK_STEP_MS;
  settings.timings.idleAfterPressMs = IDLE_AFTER_PRESS_MS;
  settings.timings.idleAfterWakeMs = IDLE_AFTER_WAKE_MS;
  settings.timings.lampTestStepMs = LAMP_TEST_STEP_MS;
  settings.lostContactAfterS = LOST_CONTACT_AFTER_S;
  settings.fileOldAfterS = FILE_OLD_AFTER_S;
  settings.checkFileAge = strstr(FRAME_URL, "/public/test/") == nullptr;

  store.begin();
  static Controller c(display, store, settings);
  controller = &c;
  uint32_t now = millis();
  controller->begin(now);   // the last good frame from flash, before WiFi is back
  lastSeen = now;
  Serial.printf("Scale %u, %s\n", (unsigned)controller->era(), controller->hasData() ? "showing the last good frame from flash" : "no frame in flash yet");

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  xTaskCreatePinnedToCore(fetchTask, "fetch", 12288, nullptr, 1, nullptr, 0);   // the radio's core; loop() runs on core 1
  ownAt = now + 5000;   // give WiFi a moment
}

void loop() {
  uint32_t now = millis();

  // People.
  for (int i = 0; i < 5; i++) {
    bool hold;
    if (pressed(buttons[i], now, hold)) {
      lastSeen = now;
      if (i < 4) controller->press(i, now);
      else if (controller->coveredPress(now)) { Serial.printf("Reset: now on scale %u\n", (unsigned)controller->era()); ownAt = now; }
    }
    if (hold && i < 4) controller->lampTest(now);
  }
  if (MOTION_PIN >= 0) {
    if (digitalRead(MOTION_PIN) == HIGH) { lastSeen = now; controller->wake(now); }
    else if (!controller->sequencer().asleep() && now - lastSeen > SLEEP_AFTER_MS) controller->sleep();
  }

  // Fetching: the board's own scale every "poll" seconds, and the next scale's file when the reset lamp is due.
  if (fetch.state.load() == 0) {
    if ((int32_t)(now - ownAt) >= 0) askFor(controller->era());
    else if (controller->wantNext() && (int32_t)(now - nextAt) >= 0) askFor(controller->era() + 1);
  }
  if (fetch.state.load() == 2) {
    const char* why = nullptr;
    if (fetch.status != 200) why = "no answer, or not 200";
    else if (fetch.tooBig) why = "the file is too big";
    else why = controller->onFetched(fetch.era, fetch.body, fetch.len, now, fetch.serverTime);
    Serial.printf("Fetched %s: %d, %s\n", fetch.url, fetch.status, why ? why : "used");
    uint32_t poll = controller->pollSeconds();
    if (fetch.era == controller->era()) {   // the board's own scale
      ownAt = now + (why ? ownRetryS : poll) * 1000UL;
      ownRetryS = why ? std::min<uint32_t>(ownRetryS * 2, poll) : RETRY_FIRST_S;
    } else {                                 // the next scale's file
      nextAt = now + (why ? nextRetryS : poll) * 1000UL;
      nextRetryS = why ? std::min<uint32_t>(nextRetryS * 2, poll) : RETRY_FIRST_S;
    }
    fetch.state.store(0);
  }

  controller->tick(now);
  int tube, digit;
  Display::Fault kind;
  while (display.readFault(tube, digit, kind))
    Serial.printf("Module fault: tube %d, digit %d, %s\n", tube, digit, kind == Display::Fault::NoStrike ? "didn't strike" : "supply");
  digitalWrite(RESET_LAMP_PIN, controller->resetLampLit() ? HIGH : LOW);
  delay(2);
}
