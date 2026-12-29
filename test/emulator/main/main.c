/*
 * SPDX-FileCopyrightText: 2026 TniveLab
 * SPDX-License-Identifier: MIT
 *
 * The firmware for run.py. TEST_KIND says what is wrong with this version: GOOD, CRASHES, LOST or UNFIT.
 */
#include <stdio.h>
#include <stdlib.h>

#include "esp_app_desc.h"
#include "esp_eth.h"
#if __has_include("esp_eth_mac_openeth.h")
#include "esp_eth_mac_openeth.h"
#endif
#include "esp_event.h"
#include "esp_idf_version.h"
#include "esp_netif.h"
#include "esp_system.h"
#include "gadgetpush.h"

// 10.0.2.2 is the computer the emulator runs on
#ifdef LOST
#define ADDRESS "http://10.0.2.2:9/u/key"   // nobody there
#else
#define ADDRESS "http://10.0.2.2:8070/u/key"
#endif

static bool self_test(void)
{
#ifdef UNFIT
    return false;
#else
    return true;
#endif
}

static void before_install(void)
{
    puts("BEFORE INSTALLATION");
}

static esp_eth_handle_t eth;

// A real chip resets its network hardware when it restarts. The emulated one goes on, and disturbs the next start.
static void stop_ethernet(void)
{
    esp_eth_stop(eth);
}

static void ethernet(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_config_t netif_config = ESP_NETIF_DEFAULT_ETH();
    esp_netif_t *netif = esp_netif_new(&netif_config);
    eth_mac_config_t mac = ETH_MAC_DEFAULT_CONFIG();
    eth_phy_config_t phy = ETH_PHY_DEFAULT_CONFIG();
    phy.autonego_timeout_ms = 100;
#if ESP_IDF_VERSION_MAJOR >= 6
    esp_eth_config_t config = ETH_DEFAULT_CONFIG(esp_eth_mac_new_openeth(&mac), esp_eth_phy_new_generic(&phy));
#else
    esp_eth_config_t config = ETH_DEFAULT_CONFIG(esp_eth_mac_new_openeth(&mac), esp_eth_phy_new_dp83848(&phy));
#endif
    ESP_ERROR_CHECK(esp_eth_driver_install(&config, &eth));
    ESP_ERROR_CHECK(esp_register_shutdown_handler(stop_ethernet));
    ESP_ERROR_CHECK(esp_netif_attach(netif, esp_eth_new_netif_glue(eth)));
    ESP_ERROR_CHECK(esp_eth_start(eth));
}

void app_main(void)
{
    printf("BOOT %s\n", esp_app_get_description()->version);
#ifdef CRASHES
    abort();
#endif
    const gadgetpush_config_t config = {
        .key = ADDRESS,
        .every_minutes = 1,
        .give_up_after_minutes = 1,
        .self_test = self_test,
        .before_install = before_install,
    };
    ethernet();
    ESP_ERROR_CHECK(gadgetpush_start_with(&config));
}
