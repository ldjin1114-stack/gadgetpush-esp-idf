// A sketch for the ESP8266 with a few functions that crash. It is only built: the tools of the core say what its addresses are.
#include "sensor.h"
Sensor thermometer;
int *nowhere = nullptr;
volatile int zero = 0;

__attribute__((noinline)) void nullWrite() {
  *nowhere = 42;                          // here: nullWrite
}
__attribute__((noinline)) int nullRead() {
  return *nowhere + 1;                    // here: nullRead
}
__attribute__((noinline)) void keep(int v) {
  thermometer.store(v);                   // from: inline
}
__attribute__((noinline)) int deeper(int n) {
  volatile char text[100];
  if (n == zero) return 0;
  text[n % 100] = (char)n;
  return deeper(n + 1) + text[0];         // here: stack
}
void setup() {
  Serial.begin(115200);
  switch (analogRead(A0) & 3) {
    case 0: nullWrite(); break;           // from: nullWrite
    case 1: Serial.println(nullRead()); break;
    case 2: keep(7); break;
    default: Serial.println(deeper(1));
  }
}
void loop() {}
