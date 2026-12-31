# GadgetPush for ESP-IDF

[![Check](https://github.com/ldjin1114-stack/gadgetpush-esp-idf/actions/workflows/check.yml/badge.svg)](https://github.com/ldjin1114-stack/gadgetpush-esp-idf/actions/workflows/check.yml)

Firmware updates over the internet for your ESP32 boards, and a way back when one does not work.

You upload one `.bin` file on [gadgetpush.app](https://gadgetpush.app/?utm_source=github&utm_medium=readme&utm_campaign=esp-idf). Every board fetches it by itself, also at a customer's place or behind a router you cannot touch. No port forwarding, no server to run. When a new version crashes or cannot reach the server any more, the board goes back to the one before.

```text
idf.py add-dependency "ldjin1114-stack/gadgetpush"
```

```c
#include "gadgetpush.h"

void app_main(void)
{
    // ... your Wi-Fi or Ethernet, as always ...
    gadgetpush_start("YOUR_DEVICE_KEY");
    // ... your own code ...
}
```

![A project page: five boards, one of them already on version 1.4.0, the other four still waiting on 1.3.2](extras/project-page.png)

When a board goes offline, a message comes to your phone or computer, on the free plan too. It is sent when the board has missed two checks in a row: with `.every_minutes = 10` that is within half an hour. Give the board a name, and the message says `Cafe sign` in place of a MAC address.

A board that crashes? Paste the `Guru Meditation Error` into the [crash decoder](https://gadgetpush.app/guides/esp32-crash-decoder?utm_source=github&utm_medium=readme&utm_campaign=esp-idf) and read what went wrong. With the `.elf` from your `build` folder it shows the line too, also for the RISC-V chips that print no backtrace. No account, and nothing leaves your browser.

A board that restarts before it prints anything of yours? The [boot log page](https://gadgetpush.app/guides/esp32-boot-log?utm_source=github&utm_medium=readme&utm_campaign=esp-idf) reads the line that the chip itself prints, such as `rst:0x10 (RTCWDT_RTC_RESET),boot:0x13`, and says what to look at.

Want to see an update arrive first? Plug a board into your computer and open [gadgetpush.app/try](https://gadgetpush.app/try?utm_source=github&utm_medium=readme&utm_campaign=esp-idf) in Chrome or Edge. The page puts a small starter on it over USB and sends a new version over Wi-Fi, in about two minutes and without an account. It replaces the firmware that is on the board.

Or let your coding tool do it. Paste this line into it, in the folder of your project:

```text
Follow https://gadgetpush.app/setup.md to add over-the-air updates to this project.
```

Before it writes code for your board, it asks which board you have and what is connected to which pin. A photo of the wiring helps, if your tool can read pictures. The answer stays in your GadgetPush project, so you give it once. Not sure which GPIO is D3 or SDA on your board? [Look it up](https://gadgetpush.app/guides/esp32-board-pins?utm_source=github&utm_medium=readme&utm_campaign=esp-idf), no account needed.

**[How to start, all settings, boards that sleep](gadgetpush/README.md)** · [The example](gadgetpush/examples/get_started) · [Changes](gadgetpush/CHANGELOG.md)

The same for [Arduino](https://github.com/ldjin1114-stack/gadgetpush-arduino) and [MicroPython](https://github.com/ldjin1114-stack/gadgetpush-micropython).

MIT license.
