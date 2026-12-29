// The smallest program that updates itself over the internet
#include "esp_app_desc.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gadgetpush.h"
#include "nvs_flash.h"
#include "protocol_examples_common.h"

void app_main(void)
{
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    ESP_ERROR_CHECK(gadgetpush_start(CONFIG_GADGETPUSH_DEVICE_KEY));   // waits for the network by itself
    ESP_ERROR_CHECK(example_connect());

    for (;;) {
        ESP_LOGI("main", "hello from version %s", esp_app_get_description()->version);   // your own code
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
}
