#include <Arduino.h>

// An object whose constructor waits for something that cannot come yet: the board hangs before setup().
volatile bool ready = false;
struct Waiting { Waiting() { while (!ready) {} } } waiting;

void setup() {
  Serial.begin(115200);
  Serial.println("setup");
}

void loop() {}
