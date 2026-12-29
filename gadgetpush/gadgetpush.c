/*
 * SPDX-FileCopyrightText: 2026 TniveLab
 * SPDX-License-Identifier: MIT
 */
#include "gadgetpush.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include "soc/soc_caps.h"

#ifndef CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
#warning "GadgetPush: set CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y, or the board cannot go back when an update does not work"
#endif
#ifndef CONFIG_MBEDTLS_CERTIFICATE_BUNDLE
#error "GadgetPush: set CONFIG_MBEDTLS_CERTIFICATE_BUNDLE=y, the board checks the certificate of the server with it"
#endif

#define SERVER "https://gadgetpush.app/u/"
#define TRIAL_CHECK_S 30           // a version on trial asks more often, so the trial is short
#define TRIAL_WAKEUPS 10           // for boards that sleep: wake-ups that a version on trial has for reaching the server
#define AFTER_FAILURE_S (5 * 60)   // the next try when nobody answered
#define QUIET_S 60                 // a download that brings nothing for this long is given up
#define BLOCK 4096                 // so much is read before it goes into the flash

// Weak, so that a board on Ethernet does not get the Wi-Fi library linked in just for its signal strength
esp_err_t esp_wifi_sta_get_ap_info(wifi_ap_record_t *ap_info) __attribute__((weak));

static const char *TAG = "gadgetpush";
static gadgetpush_config_t s_config;
static TaskHandle_t s_task;
static volatile bool s_on_trial, s_answered, s_installing;
#if SOC_RTC_FAST_MEM_SUPPORTED || SOC_RTC_SLOW_MEM_SUPPORTED
static RTC_DATA_ATTR uint8_t s_wakeups;     // while on trial. Back at 0 after every restart that is not a wake-up
#else
static uint8_t s_wakeups = TRIAL_WAKEUPS;   // this chip remembers nothing in deep sleep, so the first wake-up decides
#endif
static char s_running[65];   // SHA-256 of the image that runs now, as hex
static char s_failed[65];    // the same of an image that failed its trial on this board, or ""
static int s_status;         // HTTP status of the last answer: 200 new version, 304 nothing new
static char s_reason[24];    // why the server has nothing for this board

static bool image_hash(const esp_partition_t *slot, char hex[65])
{
    uint8_t sha[32];
    hex[0] = '\0';
    if (slot == NULL || esp_partition_get_sha256(slot, sha) != ESP_OK) return false;   // empty, or only half a download
    for (int i = 0; i < 32; i++) sprintf(hex + 2 * i, "%02x", sha[i]);
    return true;
}

static bool online(void)
{
    esp_netif_t *net = esp_netif_get_default_netif();
    esp_netif_ip_info_t ip;
    return net != NULL && esp_netif_is_netif_up(net) && esp_netif_get_ip_info(net, &ip) == ESP_OK && ip.ip.addr != 0
           && !(esp_netif_get_flags(net) & ESP_NETIF_DHCP_SERVER);   // the board's own access point leads nowhere
}

// text with everything but letters, digits, dots, dashes and underscores as %XX
static void encode(const char *text, char *out, size_t size)
{
    size_t n = 0;
    for (; *text && n + 4 <= size; text++) {
        unsigned char c = *text;
        bool plain = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || strchr(".-_", c);
        n += snprintf(out + n, size - n, plain ? "%c" : "%%%02X", c);
    }
    out[n] = '\0';
}

// The update address with everything the board has to say. NULL when there is no memory left. Free it afterwards.
static char *address(void)
{
    const char *key = s_config.key;
    bool whole = strncmp(key, "http", 4) == 0;
    char version[3 * sizeof(((esp_app_desc_t *)0)->version) + 1], health[96] = "", *url = NULL;
    uint8_t m[6] = { 0 };
    esp_read_mac(m, ESP_MAC_WIFI_STA);
    encode(esp_app_get_description()->version, version, sizeof version);
    if (!s_config.no_health) {
        wifi_ap_record_t ap = { 0 };
        int n = snprintf(health, sizeof health, "&up=%lu&reset=%d&heap=%lu&low=%lu",
                         (unsigned long)(esp_timer_get_time() / 1000000), (int)esp_reset_reason(),
                         (unsigned long)esp_get_free_heap_size(), (unsigned long)esp_get_minimum_free_heap_size());
        if (esp_wifi_sta_get_ap_info != NULL && esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
            snprintf(health + n, sizeof health - n, "&rssi=%d", ap.rssi);
        }
    }
    if (asprintf(&url, "%s%s%cid=%02X:%02X:%02X:%02X:%02X:%02X&ver=%s%s%s%s", whole ? "" : SERVER, key,
                 whole && strchr(key, '?') ? '&' : '?', m[0], m[1], m[2], m[3], m[4], m[5], version,
                 s_failed[0] ? "&bad=" : "", s_failed, health) < 0) return NULL;
    return url;
}

static esp_err_t on_http(esp_http_client_event_t *event)
{
    if (event->event_id == HTTP_EVENT_ON_HEADER && strcasecmp(event->header_key, "x-update-status") == 0) {
        strlcpy(s_reason, event->header_value, sizeof s_reason);
    }
    return ESP_OK;
}

// Asks the server, and goes along when the address forwards. ESP_OK: there is a new version, and its file comes next
static esp_err_t ask(esp_http_client_handle_t client)
{
    char rest[128];
    for (int i = 0; i < 5; i++) {
#ifndef CONFIG_ESP_HTTPS_OTA_ALLOW_HTTP
        if (esp_http_client_get_transport_type(client) != HTTP_TRANSPORT_OVER_SSL) {
            ESP_LOGE(TAG, "the address has to start with https://, or anybody on the way could send firmware");
            return ESP_ERR_NOT_SUPPORTED;
        }
#endif
        esp_err_t err = esp_http_client_open(client, 0);
        if (err != ESP_OK) return err;
        if (esp_http_client_fetch_headers(client) < 0) return ESP_ERR_INVALID_RESPONSE;
        s_status = esp_http_client_get_status_code(client);
        bool forwards = s_status == 301 || s_status == 302 || s_status == 303 || s_status == 307 || s_status == 308;
        if (!forwards) return s_status == 200 ? ESP_OK : ESP_FAIL;
        // The client keeps the text that came with this answer, and would put it in front of the next one
        for (int n = 0; n < 100 && esp_http_client_read(client, rest, sizeof rest) > 0; n++) { }
        err = esp_http_client_set_redirection(client);
        if (err != ESP_OK) return err;
        esp_http_client_close(client);
    }
    return ESP_ERR_HTTP_MAX_REDIRECT;
}

// Not with esp_https_ota: that one waits for as long as the connection lasts, also when the server sends nothing more
static esp_err_t install(esp_http_client_handle_t client)
{
    const esp_partition_t *slot = esp_ota_get_next_update_partition(NULL);
    if (slot == NULL || esp_http_client_get_content_length(client) > (int64_t)slot->size) return ESP_ERR_INVALID_SIZE;
    char *block = malloc(BLOCK);
    if (block == NULL) return ESP_ERR_NO_MEM;
    ESP_LOGI(TAG, "installing a new version");
    s_installing = true;
    if (s_config.before_install) s_config.before_install();

    esp_ota_handle_t ota = 0;
    esp_err_t err = esp_ota_begin(slot, OTA_WITH_SEQUENTIAL_WRITES, &ota);
    int64_t last_byte = esp_timer_get_time();
    for (int n = 1; err == ESP_OK && n != 0;) {   // 0: the file or the connection has come to its end
        n = esp_http_client_read(client, block, BLOCK);
        if (n > 0) {
            err = esp_ota_write(ota, block, n);
            last_byte = esp_timer_get_time();
        } else if (n < 0 && n != -ESP_ERR_HTTP_EAGAIN) {
            err = ESP_FAIL;
        } else if (n < 0 && esp_timer_get_time() - last_byte > QUIET_S * 1000000LL) {
            err = ESP_ERR_TIMEOUT;
        }
    }
    free(block);
    if (err == ESP_OK && !esp_http_client_is_complete_data_received(client)) err = ESP_ERR_INVALID_SIZE;
    if (err != ESP_OK) {
        esp_ota_abort(ota);
    } else {
        err = esp_ota_end(ota);   // checks the image
        if (err == ESP_OK) err = esp_ota_set_boot_partition(slot);
    }
    if (err != ESP_OK && s_config.install_failed) s_config.install_failed();
    return err;
}

// Asks once. Installs a new version and restarts into it, or returns false when nobody was there to answer.
static bool check(void)
{
    char *url = address();
    if (url == NULL) return false;
    esp_http_client_config_t http = {
        .url = url,
        .crt_bundle_attach = esp_crt_bundle_attach,   // checks the server certificate
        .event_handler = on_http,
        .timeout_ms = 15000,
        .keep_alive_enable = true,                    // gives up when the other side is gone
        .buffer_size_tx = 1024,
    };
    s_status = 0;
    s_reason[0] = '\0';
    esp_http_client_handle_t client = esp_http_client_init(&http);
    esp_err_t err = client == NULL ? ESP_ERR_NO_MEM : ESP_OK;
    // With the hash the server knows the file that runs here, also when its version text is not the one it was published under
    if (err == ESP_OK && s_running[0]) err = esp_http_client_set_header(client, "x-ESP32-sketch-sha256", s_running);
    if (err == ESP_OK) err = ask(client);
    bool answered = err == ESP_OK || s_status == 304;

    if (answered && s_on_trial) {
        // This version can fetch the next one, so it may stay. That comes before an installation: the other slot
        // still holds the version before.
        esp_ota_mark_app_valid_cancel_rollback();
        s_on_trial = false;
        ESP_LOGI(TAG, "this version reached the server, keeping it");
    }
    if (err == ESP_OK) {
        err = install(client);
        if (err == ESP_OK) {
            esp_http_client_cleanup(client);
            ESP_LOGI(TAG, "installed, restarting");
            vTaskDelay(pdMS_TO_TICKS(200));
            esp_restart();
        }
        s_installing = false;
        ESP_LOGW(TAG, "the new version could not be installed: %s", esp_err_to_name(err));
    } else if (answered) {
        if (s_reason[0] == '\0' || strcmp(s_reason, "current") == 0 || strcmp(s_reason, "no_release") == 0) {
            ESP_LOGI(TAG, "checked in, nothing new");
        } else {
            ESP_LOGW(TAG, "checked in, no update for this board: %s. See https://gadgetpush.app/docs/troubleshooting", s_reason);
        }
    } else if (s_status == 404) {
        ESP_LOGE(TAG, "the server does not know this device key");
    } else {
        ESP_LOGW(TAG, "check failed: %s, HTTP status %d", esp_err_to_name(err), s_status);
    }
    if (client != NULL) esp_http_client_cleanup(client);
    free(url);
    s_answered = s_status > 0 && s_status < 500;
    return s_answered;
}

static void go_back(void)
{
    ESP_LOGE(TAG, "this version did not pass its trial, going back to the one before");
    vTaskDelay(pdMS_TO_TICKS(200));
    esp_ota_mark_app_invalid_rollback_and_reboot();
    // Only reached when there is no version to go back to. Then this one stays, so that it can be updated.
    esp_ota_mark_app_valid_cancel_rollback();
    s_on_trial = false;
}

static void run(void *arg)
{
    const uint32_t every_s = s_config.every_minutes * 60;
    const int64_t trial_ends = s_config.give_up_after_minutes * 60LL * 1000000;
    for (;;) {
        uint32_t wait_s = 1;
        if (s_on_trial && esp_timer_get_time() > trial_ends) go_back();
        if (online() && (!s_on_trial || s_config.self_test == NULL || s_config.self_test())) {
            bool answered = check();
            wait_s = s_on_trial ? TRIAL_CHECK_S : answered || every_s < AFTER_FAILURE_S ? every_s : AFTER_FAILURE_S;
        }
        ulTaskNotifyTake(pdTRUE, wait_s * configTICK_RATE_HZ);
    }
}

esp_err_t gadgetpush_start_with(const gadgetpush_config_t *config)
{
    if (s_task != NULL) return ESP_OK;   // it runs already
    if (config == NULL || config->key == NULL || config->key[0] == '\0') {
        ESP_LOGE(TAG, "no device key");
        return ESP_ERR_INVALID_ARG;
    }
    if (esp_ota_get_app_partition_count() < 2) {   // with one the first update would be the last
        ESP_LOGE(TAG, "the partition table needs two slots for the app, ota_0 and ota_1: see partitions.csv in the example");
        return ESP_ERR_NOT_FOUND;
    }
    s_config = *config;
    s_config.key = strdup(config->key);
    if (s_config.key == NULL) return ESP_ERR_NO_MEM;
    if (s_config.every_minutes == 0) s_config.every_minutes = 60;
    if (s_config.every_minutes > 30 * 24 * 60) s_config.every_minutes = 30 * 24 * 60;
    if (s_config.give_up_after_minutes == 0) s_config.give_up_after_minutes = 10;

    s_on_trial = gadgetpush_on_trial();
    image_hash(esp_ota_get_running_partition(), s_running);
    image_hash(esp_ota_get_last_invalid_partition(), s_failed);
    if (strcmp(s_failed, s_running) == 0) s_failed[0] = '\0';   // the same file can sit in both slots
    ESP_LOGI(TAG, "version %s%s", esp_app_get_description()->version, s_on_trial ? ", on trial" : "");
    // Every wake-up starts the clock of the trial again, so there the wake-ups count
    if (s_on_trial && esp_reset_reason() == ESP_RST_DEEPSLEEP && s_wakeups++ >= TRIAL_WAKEUPS) go_back();

    if (xTaskCreate(run, "gadgetpush", 8192, NULL, 5, &s_task) == pdPASS) return ESP_OK;
    free((char *)s_config.key);
    s_task = NULL;
    return ESP_ERR_NO_MEM;
}

esp_err_t gadgetpush_start(const char *key)
{
    gadgetpush_config_t config = { .key = key };
    return gadgetpush_start_with(&config);
}

void gadgetpush_check_now(void)
{
    if (s_task != NULL) xTaskNotifyGive(s_task);
}

bool gadgetpush_on_trial(void)
{
    esp_ota_img_states_t state;
    return esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK
           && state == ESP_OTA_IMG_PENDING_VERIFY;
}

bool gadgetpush_wait(uint32_t seconds)
{
    int64_t end = esp_timer_get_time() + seconds * 1000000LL;
    while (s_task != NULL && !s_answered && (s_installing || esp_timer_get_time() < end)) vTaskDelay(pdMS_TO_TICKS(50));
    return s_answered;
}
