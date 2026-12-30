#include <Arduino.h>
#include "esp_flash.h"
#include "zoo.h"

uint32_t kind = 0;

void setup() {
  Serial.begin(115200);
  esp_flash_read(NULL, &kind, 0x3F0000, sizeof(kind));   // which way to crash: the runner writes it there
  Serial.printf("\n### %d\n", (int)kind);
}

void loop() {
  crash(kind);
  delay(1000);
}
