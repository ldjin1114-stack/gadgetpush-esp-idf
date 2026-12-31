#include <Arduino.h>
#include <esp_system.h>

const char* resetReasonText(int reason) {
  switch (reason) {
    case 1: return "power on";
    case 2: return "reset pin";
    case 3: return "restarted by its own program";
    case 4: return "crash";
    case 5: return "interrupt watchdog";
    case 6: return "task watchdog";
    case 7: return "another watchdog";
    case 8: return "woke up from deep sleep";
    case 9: return "supply voltage too low";
    case 10: return "reset over SDIO";
    case 11: return "reset over USB";
    case 12: return "reset by a debugger";
    case 13: return "eFuse error";
    case 14: return "power glitch";
    case 15: return "CPU lock-up";
    default: return "unknown";
  }
}

void setup() {
  Serial.begin(115200);
  delay(2000); // time to open the serial monitor
  int reason = (int)esp_reset_reason();
  Serial.printf("reset reason %d: %s\n", reason, resetReasonText(reason));
}

void loop() {}
