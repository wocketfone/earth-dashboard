// Z550M single-tube bench test (Earth Dashboard, Build A step 1)
//
// Each starter st0..st9 goes through its own 330 kOhm resistor to D2..D11.
// The tube's anode (pin 10) is wired to Arduino GND. Never wire any tube pin
// straight to an Arduino pin: the 330 kOhm resistor is what keeps the high
// voltage out of the Arduino if something is wired wrong.
//
// How it selects a digit (Philips data sheet, page 2): every starter sits at
// the anode's potential (pin LOW = 0 V), and the chosen one is raised 5 V
// (pin HIGH). On the next rise of the rectified supply, that digit strikes.
//
// With nothing connected over USB it runs the lamp test forever: 0 to 9,
// one second each. Over USB (Serial Monitor, 9600 baud, "No line ending"):
//   0..9  show that digit and stay there
//   l     lamp test, 0 to 9, one second each, repeating
//   s     the dashboard's cold-start sweep: 0 to 9, rest at 5, step to 7
//   n     no starter raised (all LOW): see whether the tube picks a digit by itself
//   ?     print what it's doing

const uint8_t STARTER_PIN[10] = {2, 3, 4, 5, 6, 7, 8, 9, 10, 11};  // st0..st9

enum Mode { LAMP, HOLD, SWEEP, NONE };
Mode mode = LAMP;
int8_t shown = -1;          // digit whose starter is raised, -1 for none
unsigned long stepAt = 0;   // when the current step started
uint8_t step = 0;

void show(int8_t d) {
  for (uint8_t i = 0; i < 10; i++) digitalWrite(STARTER_PIN[i], LOW);
  if (d >= 0 && d <= 9) digitalWrite(STARTER_PIN[d], HIGH);
  shown = d;
}

void setup() {
  for (uint8_t i = 0; i < 10; i++) {
    digitalWrite(STARTER_PIN[i], LOW);
    pinMode(STARTER_PIN[i], OUTPUT);
  }
  Serial.begin(9600);
  Serial.println(F("Z550M bench test. Keys: 0-9 hold, l lamp test, s sweep, n none, ? status"));
  show(0);
  stepAt = millis();
}

// Cold-start sweep, as in the emulator: up 0..9, back to 5, rest 5 s, then one step at a time to 7.
const int8_t SWEEP_DIGITS[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 8, 7, 6, 5, 5, 6, 7};
const uint16_t SWEEP_MS[]   = {250, 250, 250, 250, 250, 250, 250, 250, 250, 400, 250, 250, 250, 250, 5000, 500, 500};
const uint8_t SWEEP_LEN = sizeof(SWEEP_DIGITS);

void loop() {
  if (Serial.available()) {
    char c = Serial.read();
    if (c >= '0' && c <= '9') { mode = HOLD; show(c - '0'); }
    else if (c == 'l') { mode = LAMP; step = 0; show(0); stepAt = millis(); }
    else if (c == 's') { mode = SWEEP; step = 0; show(SWEEP_DIGITS[0]); stepAt = millis(); }
    else if (c == 'n') { mode = NONE; show(-1); }
    if (c != '\r' && c != '\n') {
      Serial.print(F("mode="));
      Serial.print(mode == LAMP ? F("lamp test") : mode == HOLD ? F("hold") : mode == SWEEP ? F("sweep") : F("none"));
      Serial.print(F(" starter raised="));
      Serial.println(shown);
    }
  }

  unsigned long now = millis();
  if (mode == LAMP && now - stepAt >= 1000) {
    stepAt = now;
    step = (step + 1) % 10;
    show(step);
  } else if (mode == SWEEP && step + 1 < SWEEP_LEN && now - stepAt >= SWEEP_MS[step]) {
    stepAt = now;
    step++;
    show(SWEEP_DIGITS[step]);
  }
}
