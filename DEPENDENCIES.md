# Dependencies and reproducibility — Mortal DIV Mark 1.0.0

Exact pins used by `platformio.ini` (environment `nm-cyd-c5`) and CI.
Anything not listed as pinned is called out honestly below.

## Toolchain / platform

| Item | Pin |
|---|---|
| PlatformIO Core (local build) | 6.2.0.post1 (Python 3.12) |
| Platform | pioarduino platform-espressif32 `55.03.39` (fixed release zip URL in `platformio.ini`; Arduino-ESP32 3.3.9) |
| Framework libs | `framework-arduinoespressif32-libs` fixed tarball `main_esp32-arduino-libs-20260826-181233` (URL in `platformio.ini`) |
| Board | `boards/_jsonfiles/esp32c5.json` in-repo (ESP32-C5, 16 MB flash) |
| Partitions | `custom_16Mb.csv` in-repo (app0/app1 OTA slots, 6 MB each) |

## Fetched libraries (`lib_deps`, exact versions)

| Library | Version | Licence |
|---|---|---|
| paulstoffregen/XPT2046_Touchscreen | 0.0.0-alpha+sha.26b691b2c8 | MIT-style (header) |
| xreef/PCF8574 library | 2.4.0 | MIT |
| nrf24/RF24 | 1.4.11 | GPL-2.0 (see NOTICE compatibility note) |
| sui77/rc-switch | 2.6.4 | LGPL-2.1-or-later |
| kosme/arduinoFFT | 2.0.4 | GPL-3.0-or-later |
| h2zero/NimBLE-Arduino | 2.5.1 | Apache-2.0 |
| bblanchon/ArduinoJson | 7.4.2 | MIT |
| BorisKofman/IRremoteESP8266 | commit `652921bb12866b838c15278468e9eb88b72a4e7e` (2.8.6) | LGPL-2.1 |
| adafruit/Adafruit BusIO | 1.17.4 | MIT |

IRremoteESP8266 was previously tracked by moving branch name; it is
now pinned to the exact commit the Mark 1.0.0 build used.

## Vendored libraries (`lib/`, in-repo)

| Library | Version | Licence file |
|---|---|---|
| TFT_eSPI | 2.5.43 | `lib/TFT_eSPI/license.txt` |
| Adafruit PN532 (locally fixed) | 1.3.4 | `lib/Adafruit_PN532/license.txt` |
| SmartRC-CC1101-Driver-Lib | 2.5.7 | `lib/SmartRC-CC1101-Driver-Lib/LICENSE.txt` |

## Honest reproducibility limits

- Platform/framework URLs are version-pinned but not hash-pinned in
  `platformio.ini`; PlatformIO does not verify a SHA-256 for them.
  Record the SHA-256 of the downloaded archives with each release
  (CI prints SHA-256 of the built factory/app images).
- GitHub Actions in `.github/workflows/build.yml` are pinned by
  major version tag, not by commit SHA.
- Bit-for-bit reproducibility is not claimed: build paths/timestamps
  may differ. Same source + same pins = same feature build; verify
  release images by the published SHA-256, not by rebuilding.
