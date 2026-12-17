
#include <Arduino.h>

// Pixhawk -> Arduino Uno R4 -> ZS-X11H V2
//
// Input:
// Pixhawk MAIN OUT 1 signal -> D2
//
// Outputs:
// Arduino A0 DAC -> Controller analogue speed input
// Arduino D7      -> Controller DIR
//
// Ground:
// Arduino GND -> Pixhawk GND and controller signal GND

const int PWM_IN = 2;
const int ANALOG_OUT = A0;
const int DIR_PIN = 7;

// ---------------- PWM SETTINGS ----------------

const int NEUTRAL_US = 1500;
const int MIN_VALID_US = 1000;
const int MAX_VALID_US = 2000;
const int DEAD_BAND = 20;

const unsigned long PWM_TIMEOUT_US = 30000UL;

// ---------------- DAC SETTINGS ----------------

const int DAC_MAX = 4095;
const int DAC_TEST_LIMIT = 819;

// ---------------- DIRECTION SETTINGS ----------------

// VERIFIED USING MULTIMETER
// D7 HIGH = FORWARD
// D7 LOW  = REVERSE

const int DIR_FORWARD = HIGH;
const int DIR_REVERSE = LOW;

// ---------------- CONTROL VARIABLES ----------------

bool enabled = false;
bool neutralObserved = false;
bool startedSinceEnable = false;

enum Direction {
  REVERSE = -1,
  FORWARD = 1
};

Direction currentDirection = FORWARD;

unsigned long lastPrintMs = 0;

// ---------------- OUTPUT FUNCTIONS ----------------

void safeOutput() {
  analogWrite(ANALOG_OUT, 0);
}

void setDirection(Direction direction) {

  if (direction == FORWARD) {

    digitalWrite(DIR_PIN, DIR_FORWARD);
    currentDirection = FORWARD;

  } else {

    digitalWrite(DIR_PIN, DIR_REVERSE);
    currentDirection = REVERSE;
  }
}

// ---------------- SETUP ----------------

void setup() {

  Serial.begin(115200);

  pinMode(PWM_IN, INPUT);
  pinMode(DIR_PIN, OUTPUT);

  analogWriteResolution(12);

  // Initial safe output
  safeOutput();

  // Initial direction = FORWARD
  setDirection(FORWARD);

  Serial.println();
  Serial.println("PIXHAWK -> ARDUINO -> ZS-X11H V2");
  Serial.println("--------------------------------");

  Serial.println("D2 = PWM INPUT");
  Serial.println("D7 = DIRECTION OUTPUT");
  Serial.println("A0 = DAC OUTPUT");

  Serial.println();
  Serial.println("DIR HIGH = FORWARD");
  Serial.println("DIR LOW  = REVERSE");

  Serial.println();
  Serial.println("E = ENABLE");
  Serial.println("S = STOP");

  Serial.println();
  Serial.println("PWM > 1520 us  = FORWARD");
  Serial.println("PWM 1480-1520  = NEUTRAL");
  Serial.println("PWM < 1480 us  = REVERSE");

  Serial.println();
  Serial.println("DAC LIMIT = 819 / 4095");

  Serial.println("--------------------------------");
}

// ---------------- MAIN LOOP ----------------

void loop() {

  // 1. SERIAL COMMANDS

  while (Serial.available() > 0) {

    char c = Serial.read();

    if (c == 'E' || c == 'e') {

      enabled = true;

      neutralObserved = false;
      startedSinceEnable = false;

      safeOutput();

      Serial.println(
        "ENABLE REQUESTED - Move throttle to NEUTRAL."
      );
    }

    else if (c == 'S' || c == 's') {

      enabled = false;

      neutralObserved = false;
      startedSinceEnable = false;

      safeOutput();

      Serial.println("STOP - A0 = 0.");
    }
  }

  // 2. READ PIXHAWK PWM

  unsigned long pulseUs =
      pulseIn(PWM_IN, HIGH, PWM_TIMEOUT_US);

  // 3. PWM SIGNAL VALIDATION

  if (pulseUs < MIN_VALID_US ||
      pulseUs > MAX_VALID_US) {

    safeOutput();

    // Require neutral after signal loss
    neutralObserved = false;
    startedSinceEnable = false;

    if (millis() - lastPrintMs >= 500) {

      lastPrintMs = millis();

      Serial.println(
        "PWM SIGNAL LOST - A0 = 0; waiting for neutral."
      );
    }

    return;
  }

  // 4. DISABLED CONDITION

  if (!enabled) {

    safeOutput();
    return;
  }

  // 5. NEUTRAL COMMAND

  if (pulseUs >= NEUTRAL_US - DEAD_BAND &&
      pulseUs <= NEUTRAL_US + DEAD_BAND) {

    safeOutput();

    neutralObserved = true;

    if (millis() - lastPrintMs >= 200) {

      lastPrintMs = millis();

      Serial.print("PWM: ");
      Serial.print(pulseUs);

      Serial.print(" us | NEUTRAL");
      Serial.print(" | DAC: 0");

      Serial.print(" | DIR: ");
      Serial.println(
        digitalRead(DIR_PIN) == HIGH ? "HIGH" : "LOW"
      );
    }

    return;
  }

  // 6. DETERMINE DIRECTION AND SPEED

  Direction requestedDirection;
  int dacValue = 0;

  if (pulseUs > NEUTRAL_US + DEAD_BAND) {

    // FORWARD

    requestedDirection = FORWARD;

    int forwardUs = constrain(
      (int)pulseUs - (NEUTRAL_US + DEAD_BAND),
      0,
      MAX_VALID_US - (NEUTRAL_US + DEAD_BAND)
    );

    dacValue =
      (long)forwardUs * DAC_TEST_LIMIT /
      (MAX_VALID_US - (NEUTRAL_US + DEAD_BAND));

  }

  else {

    // REVERSE

    requestedDirection = REVERSE;

    int reverseUs = constrain(
      (NEUTRAL_US - DEAD_BAND) - (int)pulseUs,
      0,
      (NEUTRAL_US - DEAD_BAND) - MIN_VALID_US
    );

    dacValue =
      (long)reverseUs * DAC_TEST_LIMIT /
      ((NEUTRAL_US - DEAD_BAND) - MIN_VALID_US);
  }

  // 7. FIRST MOVEMENT SAFETY CHECK

  if (!startedSinceEnable && !neutralObserved) {

    safeOutput();

    if (millis() - lastPrintMs >= 300) {

      lastPrintMs = millis();

      Serial.println("WAITING FOR NEUTRAL");
    }

    return;
  }

  // 8. DIRECTION REVERSAL SAFETY CHECK

  if (requestedDirection != currentDirection &&
      !neutralObserved) {

    safeOutput();

    if (millis() - lastPrintMs >= 300) {

      lastPrintMs = millis();

      Serial.println(
        "DIRECTION CHANGE BLOCKED - Return throttle to neutral."
      );
    }

    return;
  }

  // 9. UPDATE DIRECTION

  if (requestedDirection != currentDirection) {

    // Remove speed command before changing direction
    safeOutput();

    setDirection(requestedDirection);
  }

  // Consume neutral confirmation
  neutralObserved = false;
  startedSinceEnable = true;

  // 10. UPDATE DAC OUTPUT

  analogWrite(ANALOG_OUT, dacValue);

  // 11. SERIAL MONITOR

  if (millis() - lastPrintMs >= 200) {

    lastPrintMs = millis();

    Serial.print("PWM: ");
    Serial.print(pulseUs);

    Serial.print(" us | Direction: ");

    Serial.print(
      currentDirection == FORWARD ? "FORWARD" : "REVERSE"
    );

    Serial.print(" | D7: ");

    Serial.print(
      digitalRead(DIR_PIN) == HIGH ? "HIGH" : "LOW"
    );

    Serial.print(" | DAC: ");
    Serial.print(dacValue);

    Serial.print(" / ");
    Serial.print(DAC_MAX);

    Serial.print(" | Enabled: ");
    Serial.println(enabled ? "YES" : "NO");
  }
}
