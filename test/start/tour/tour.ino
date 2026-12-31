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

#include <esp_attr.h>

// Every start asks for the next kind of restart, so that one run shows the number behind each.
RTC_NOINIT_ATTR uint32_t mark, step;

void setup() {
  Serial.begin(115200);
  delay(300);
  int reason = (int)esp_reset_reason();
  Serial.printf("reset reason %d: %s\n", reason, resetReasonText(reason));
  if (mark != 0x52535421) { mark = 0x52535421; step = 0; }
  Serial.printf("step %u\n", (unsigned)step);
  Serial.flush();
  switch (step++) {
    case 0: ESP.restart(); break;
    case 1: *(volatile int*)4 = 1; break;
    case 2: abort(); break;
    case 3: esp_sleep_enable_timer_wakeup(300000); esp_deep_sleep_start(); break;
    default: Serial.println("the tour is over"); Serial.flush();
  }
}

void loop() { delay(1000); }
