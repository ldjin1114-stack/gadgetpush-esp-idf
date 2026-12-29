# Changes

## 0.1.3

- Fixed: when the server went quiet during a download but kept the connection open, the board waited for it without end. What `before_install` had switched off stayed off, and a board that sleeps stayed awake. Now a download that brings nothing for a minute is given up, and the board tries again at its next check.
- New: `install_failed`. It runs when a new version could not be installed and the board goes on with the one it has, for example to switch the motors on again.
- An address that does not start with `https://` is refused, also when an `https` address forwards to it. Until now it was used without a word, although nobody can prove there who sends the firmware.
- A file that is too large for its slot is refused before `before_install` runs.

## 0.1.2

- Only the README is new, the code is that of 0.1.1. There is one line to paste into a coding tool, the steps 1 to 6 are one list again, and the mail address is no longer a link that leads nowhere.

## 0.1.1

- Fixed, for ESP-IDF 5.1 to 5.4: a check that found nothing new was taken for an update. `before_install` ran at every check, so what it switches off stayed off, and the log said "the new version could not be installed". No firmware was changed by this, and real updates arrived. With ESP-IDF 5.5 and newer it did not happen.
- Every change now also runs on emulated boards: an ESP32 with ESP-IDF 5.1 to 6.1 and an ESP32-C3 with 5.3 to 6.1. That is how the mistake above was found.

## 0.1.0

The first version. Checks for a new version once an hour, installs it, and goes back to the version before when the new one crashes, does not reach the server or fails your own test. With settings for the time between two checks, a function before the installation and boards that sleep.
