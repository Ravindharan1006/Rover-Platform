#include <Arduino.h>

// ZS-X11H V2 direction bench test — no Pixhawk needed. WHEEL OFF THE GROUND.
//
// Serial commands (115200):
//   f  -> DIR forward (D7 HIGH)      r -> DIR reverse (D7 LOW)
//   0  -> stop (DAC 0)
//   1..4 -> fixed low speeds (DAC 200, 400, 600, 819)
// DIR can only change when DAC has been 0 for at least 1.5 s,
// so every test starts from a stopped wheel.

const int ANALOG_OUT = A0;
const int DIR_PIN    = 7;

const int levels[] = {0, 200, 400, 600, 819};
int dac = 0;
unsigned long zeroSince = 0;

void setDac(int v) {
  if (v == 0 && dac != 0) zeroSince = millis();
  dac = v;
  analogWrite(ANALOG_OUT, dac);
}

void setup() {
  Serial.begin(115200);
  pinMode(DIR_PIN, OUTPUT);
  digitalWrite(DIR_PIN, HIGH);
  analogWriteResolution(12);
  setDac(0);
  zeroSince = millis();
  Serial.println("Bench test: f / r / 0 / 1-4");
}

void loop() {
  if (!Serial.available()) return;
  char c = Serial.read();

  if (c == 'f' || c == 'r') {
    if (dac != 0 || millis() - zeroSince < 1500) {
      Serial.println("Stop first (send 0) and wait 1.5 s.");
      return;
    }
    digitalWrite(DIR_PIN, c == 'f' ? HIGH : LOW);
    Serial.println(c == 'f' ? "DIR = HIGH (forward)" : "DIR = LOW (reverse)");
  } else if (c >= '0' && c <= '4') {
    setDac(levels[c - '0']);
    Serial.print("DAC = "); Serial.print(dac);
    Serial.print(" | D7 = ");
    Serial.println(digitalRead(DIR_PIN) == HIGH ? "HIGH" : "LOW");
  }
}
