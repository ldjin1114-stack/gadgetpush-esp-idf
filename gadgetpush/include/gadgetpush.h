/*
 * GadgetPush: firmware updates over the internet for ESP32 boards.
 *
 * The board asks gadgetpush.app whether there is a new version for it. When there is, it installs it and restarts.
 * A new version runs on trial until it has reached the server once. When it cannot, the board goes back to the
 * version before.
 *
 * Get a device key at https://gadgetpush.app (free for 5 boards).
 *
 * SPDX-FileCopyrightText: 2026 TniveLab
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char *key;                  // The device key of your project, "gp_...". Its whole update address works too
    uint32_t every_minutes;           // Time between two checks. 0: 60
    uint32_t give_up_after_minutes;   // How long a new version may run without reaching the server before the board goes
                                      // back to the one before. 0: 10
    bool (*self_test)(void);          // Asked while a new version is on trial. Return true once everything that has to
                                      // work does. Until then the trial goes on. NULL: reaching the server is enough
    void (*before_install)(void);     // Runs before a new version is written: switch motors off here
    void (*install_failed)(void);     // Runs when that did not work and this version goes on: switch them on again
    bool no_health;                   // true: do not send uptime, reset reason, free memory and Wi-Fi signal
} gadgetpush_config_t;

/*
 * Starts a task that checks for a new version as soon as the board is online, and then once an hour.
 * Call it once, anywhere in app_main(). It waits for the network by itself, Wi-Fi or Ethernet.
 *
 * ESP_ERR_INVALID_ARG: no key. ESP_ERR_NOT_FOUND: the partition table does not have two app slots, ota_0 and ota_1.
 */
esp_err_t gadgetpush_start(const char *key);

// The same with settings. Whatever you leave out keeps its default.
esp_err_t gadgetpush_start_with(const gadgetpush_config_t *config);

// Checks right now instead of at the end of the hour, for example when somebody presses a button.
void gadgetpush_check_now(void);

// True until a new version has passed its trial. Works before gadgetpush_start() too.
bool gadgetpush_on_trial(void);

/*
 * For boards that sleep: waits until the server has answered, but not longer than this. An installation that has begun
 * is finished in any case. Returns false when there was no answer.
 */
bool gadgetpush_wait(uint32_t seconds);

#ifdef __cplusplus
}
#endif
