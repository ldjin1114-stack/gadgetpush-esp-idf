# GadgetPush for ESP-IDF

Firmware updates over the internet for your ESP32 boards, and a way back when one does not work.

You upload one `.bin` file on [gadgetpush.app](https://gadgetpush.app/?utm_source=idf-component&utm_medium=readme&utm_campaign=home). Every board fetches it by itself, also at a customer's place or behind a router you cannot touch. No port forwarding, no server to run. When a new version crashes or cannot reach the server any more, the board goes back to the one before.

```c
#include "gadgetpush.h"

void app_main(void)
{
    // ... your Wi-Fi or Ethernet, as always ...
    gadgetpush_start("YOUR_DEVICE_KEY");
    // ... your own code ...
}
```

A task of its own waits until the board is online. Then it asks for a new version, right away and once an hour, and installs it.

On the project page you see which board runs what, and you decide how many boards get a new version first:

![A project page: five boards, one of them already on version 1.4.0, the other four still waiting on 1.3.2](https://raw.githubusercontent.com/ldjin1114-stack/gadgetpush-esp-idf/main/extras/project-page.png)

## Start

Do you use a coding tool such as Claude Code, Cursor or Codex? Paste this line into it, in the folder of your project:

```text
Follow https://gadgetpush.app/setup.md to add over-the-air updates to this project.
```

It does the steps below. You approve the sign-in and plug the board in once.

By hand:

1.  [Create a free account](https://gadgetpush.app/signup?utm_source=idf-component&utm_medium=readme&utm_campaign=start) (5 boards, no credit card), add a project and copy its device key.

2.  Add the component to your project:

    ```text
    idf.py add-dependency "ldjin1114-stack/gadgetpush"
    ```

3.  Put these lines into `sdkconfig.defaults`, and a copy of [partitions.csv](https://github.com/ldjin1114-stack/gadgetpush-esp-idf/blob/main/gadgetpush/examples/get_started/partitions.csv) next to it. The table has two slots for the app: the old version stays while the new one comes in. The last line lets the board go back to it. If your project already has a file `sdkconfig`, set the four in `idf.py menuconfig`. The defaults only count when that file is made anew.

    ```text
    CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y
    CONFIG_PARTITION_TABLE_CUSTOM=y
    CONFIG_PARTITION_TABLE_CUSTOM_FILENAME="partitions.csv"
    CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y
    ```

4.  Give your build a version, in the `CMakeLists.txt` of the project and before `project()`:

    ```cmake
    set(PROJECT_VER "1.0.0")
    ```

5.  Call `gadgetpush_start()` and flash the board over USB, one last time. It shows up on the project page.

6.  Change something, change `PROJECT_VER` to `1.0.1` and run `idf.py build`. Upload `build/<your project>.bin` on the project page under the same version, `1.0.1`. The board installs it at its next check, or right away when you restart it.

Would you rather start from something that runs? Take the example:

```text
idf.py create-project-from-example "ldjin1114-stack/gadgetpush:get_started"
```

Keep the device key out of public code: whoever has it can download your firmware.

## What it does for you

- **It checks the server.** The connection is verified with the certificate bundle of ESP-IDF, so a board only takes firmware from the real server. An address without `https` is refused.
- **It undoes a bad update.** A new version runs on trial until it has reached the server once. If it crashes first, or has no contact for 10 minutes, the board starts the version before. The project page then shows `rolled_back`, the board is not sent that version again, and a version that fails on two boards stops by itself.
- **It does not wait for ever.** When a download brings nothing for a minute, the board gives it up, goes on with the version it has and tries again at its next check.
- **It keeps the way back open.** A new download would overwrite the last version known to work, so a version on trial is confirmed before the next one is written.
- **It tells you how the board is doing.** With each check go the time since the start, why the board started, the free memory and the Wi-Fi signal. The project page shows whether the last restart was a crash, a watchdog or a weak power supply. See [Board health](https://gadgetpush.app/docs#board-health).

## Settings

All of them are optional.

```c
static bool self_test(void)      { return sensor_answers() && display_answers(); }
static void before_install(void) { motor_off(); }
static void install_failed(void) { motor_on(); }

const gadgetpush_config_t config = {
    .key = "YOUR_DEVICE_KEY",
    .every_minutes = 15,
    .self_test = self_test,
    .before_install = before_install,
    .install_failed = install_failed,
};
gadgetpush_start_with(&config);
```

| Setting | What it does |
| --- | --- |
| `every_minutes` | Time between two checks. 60 when you leave it out. |
| `give_up_after_minutes` | How long a new version may run without reaching the server before the board goes back. 10 when you leave it out. |
| `self_test` | Asked while a new version is on trial. Return `true` once everything that has to work does. If that does not happen in time, the board goes back. |
| `before_install` | Runs before a new version is written, for example to switch motors off. |
| `install_failed` | Runs when that did not work and the board goes on with the version it has, for example to switch them on again. |
| `no_health` | `true`: does not send how the board is doing. |

| Call | What it does |
| --- | --- |
| `gadgetpush_check_now()` | Checks right now, for example when somebody presses a button. |
| `gadgetpush_on_trial()` | `true` until a new version has passed its trial. |
| `gadgetpush_wait(seconds)` | For boards that sleep: waits until the server has answered, at most this long. |

## Boards that sleep

Check at some of the wake-ups only, and stay awake until the answer is there:

```c
static RTC_DATA_ATTR int wakeups;

void app_main(void)
{
    if (wakeups++ % 24 == 0 || gadgetpush_on_trial()) {
        connect();                 // your Wi-Fi
        gadgetpush_start("YOUR_DEVICE_KEY");
        gadgetpush_wait(30);       // an installation that has begun is always finished
    }
    // ... read the sensor ...
    esp_deep_sleep(60 * 60 * 1000000LL);
}
```

Add `CONFIG_BOOTLOADER_SKIP_VALIDATE_IN_DEEP_SLEEP=y` to `sdkconfig.defaults`. A new version then has ten wake-ups for reaching the server. Without that line the first sleep decides: a version that has not reached the server by then is taken back.

## Good to know

- At each check the board sends its MAC address, its version and the checksum of the firmware that runs. That is how the server tells boards apart. The component adds how the board is doing.
- It works with any default network of `esp_netif`, Wi-Fi or Ethernet. The board's own access point does not count as one.
- Do your boards ask an address on your own domain? Give the whole address in place of the key: `gadgetpush_start("https://update.example.com/lamp")`. If you want to leave one day, change where it leads. The boards notice nothing.
- Tried on a real XIAO ESP32C6 with ESP-IDF 6.1.1: an update, a restart in the middle of a download, a server that goes quiet in the middle of one, a version that crashes, one that cannot reach the server, one whose self-test passes late, a board that sleeps, and an address that forwards from somewhere else. On the same board with ESP-IDF 5.5.5: an update.
- It needs ESP-IDF 5.1 or newer. [Every change is built](https://github.com/ldjin1114-stack/gadgetpush-esp-idf/actions/workflows/check.yml) for the ESP32, C2, C3, C5, C6, C61, S2 and S3, and then runs on an emulated ESP32 (ESP-IDF 5.1 to 6.1) and ESP32-C3 (5.4 to 6.1): updates, a power cut in the middle of a download, a server that goes quiet, an address that forwards, a version that crashes, one that cannot reach the server, and one that fails its own test.
- Of real boards, only the ESP32-C6 has run it so far. With another chip, try one board on your desk first.
- You can do the same with a file of your own, without this component: [ESP-IDF updates step by step](https://gadgetpush.app/docs/esp-idf).

## Help

[When a board does not update](https://gadgetpush.app/docs/troubleshooting) · [Error messages of ESP-IDF updates](https://gadgetpush.app/guides/esp-idf-ota-errors) · [Ask or report something](https://github.com/ldjin1114-stack/gadgetpush-esp-idf/issues) · mail `support@gadgetpush.app`

MIT license.
