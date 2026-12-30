#include "esp_flash.h"
#include "zoo.h"

extern "C" void app_main(void) {
  uint32_t kind = 0;
  ESP_ERROR_CHECK(esp_flash_read(nullptr, &kind, 0x3F0000, sizeof(kind)));   // which way to crash: the runner writes it there
  printf("\n### %d\n", (int)kind);
  crash((int)kind);
}
