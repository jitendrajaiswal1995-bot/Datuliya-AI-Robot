#include <Arduino.h>

// Boot-Safe Pins: Left Hand (D0, D1, D2, D4), Right Hand (D5, D6, D7, D8)
const int L_PINS[4] = {D0, D1, D2, D4};
const int R_PINS[4] = {D5, D6, D7, D8};

const int HALF_STEP[8][4] = {
  {1,0,0,0}, {1,1,0,0}, {0,1,0,0}, {0,1,1,0},
  {0,0,1,0}, {0,0,1,1}, {0,0,0,1}, {1,0,0,1}
};

void releaseCoils() {
  for (int i = 0; i < 4; i++) {
    digitalWrite(L_PINS[i], LOW);
    digitalWrite(R_PINS[i], LOW);
  }
}

void moveHands(int stepsL, int stepsR) {
  int maxSteps = max(abs(stepsL), abs(stepsR));
  int dirL = (stepsL >= 0) ? 1 : -1;
  int dirR = (stepsR >= 0) ? 1 : -1;

  for (int s = 0; s < maxSteps; s++) {
    if (s < abs(stepsL)) {
      int idxL = (dirL > 0) ? (s % 8) : (7 - (s % 8));
      for (int p = 0; p < 4; p++) digitalWrite(L_PINS[p], HALF_STEP[idxL][p]);
    }
    if (s < abs(stepsR)) {
      int idxR = (dirR > 0) ? (s % 8) : (7 - (s % 8));
      for (int p = 0; p < 4; p++) digitalWrite(R_PINS[p], HALF_STEP[idxR][p]);
    }
    delay(2);
  }
  releaseCoils();
}

void runGesture(String cmd) {
  cmd.trim();
  if (cmd == "H:WAVE_R") {
    moveHands(0, 600);
    for (int i = 0; i < 2; i++) { moveHands(0, -250); moveHands(0, 250); }
    moveHands(0, -600);
  } 
  else if (cmd == "H:WAVE_L") {
    moveHands(600, 0);
    for (int i = 0; i < 2; i++) { moveHands(-250, 0); moveHands(250, 0); }
    moveHands(-600, 0);
  } 
  else if (cmd == "H:BOTH_UP") {
    moveHands(650, 650);
    delay(500);
    moveHands(-650, -650);
  } 
  else if (cmd == "H:NAMASTE") {
    moveHands(480, 480);
    delay(1200);
    moveHands(-480, -480);
  } 
  else if (cmd == "H:DANCE") {
    for (int i = 0; i < 3; i++) {
      moveHands(450, -450);
      moveHands(-450, 450);
    }
  }
}

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < 4; i++) {
    pinMode(L_PINS[i], OUTPUT);
    pinMode(R_PINS[i], OUTPUT);
  }
  releaseCoils();
  delay(400);
  runGesture("H:WAVE_R");
}

void loop() {
  if (Serial.available()) {
    runGesture(Serial.readStringUntil('\n'));
  }
}
