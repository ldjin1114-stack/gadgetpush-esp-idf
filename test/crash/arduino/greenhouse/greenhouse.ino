// Three beds, one sensor in each. The pump runs when one of them is dry.
#include "SoilSensor.h"

const int PUMP = 26;
SoilSensor *bed[3];

int driestBed() {
  int driest = 100;
  for (int i = 0; i < 3; i++) {
    int now = bed[i]->moisture();
    if (now < driest) driest = now;
  }
  return driest;
}

void waterIfNeeded() {
  bool dry = driestBed() < 30;
  Serial.println(dry ? "pump on" : "pump off");
  digitalWrite(PUMP, dry ? HIGH : LOW);
}

void setup() {
  Serial.begin(115200);
  pinMode(PUMP, OUTPUT);
  bed[0] = new SoilSensor(32);
  bed[1] = new SoilSensor(33);
  Serial.println("Greenhouse 1.4.0");
}

void loop() {
  waterIfNeeded();
  delay(1000);
}
