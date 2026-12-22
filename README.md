# Mortal DIV — Mark 1.0.0

**By Nabin** · Muhammad Nabin (The Tech Mortal)
Mail: muhammadnabin.dev@gmail.com · GitHub: [github.com/muhammadnabin](https://github.com/muhammadnabin) · Web: Not available yet

Mortal DIV is a full-featured RF / wireless research firmware for the
**NM-CYD-C5 + NM-RF-HAT** only (ESP32-C5, dual-band Wi-Fi 6, BLE 5.3,
16 MB flash + 8 MB PSRAM, 2.8" 240×320 ST7789 resistive touch).
Do not flash it on a classic CYD or any other board.

Based on the upstream [ESP32-DIV V2](https://github.com/cifertech/ESP32-DIV)
feature set by cifertech (MIT, see LICENSE — attribution retained), ported
and heavily reworked for this hardware:

- Brand-new Mortal DIV UI — Matrix grid background, green theme with
  cyan/yellow glitch-neon accents (red only where functional, e.g. Jam
  Detector), readable text everywhere, animated skull
- Big-row main menu with **PREV / OPEN / NEXT** — no scroll dependence on
  the resistive display, every category separate, **no More menu**:
  WiFi, Bluetooth, 2.4GHz, SubGHz, IR Remote, **Mortal TV-B-Gone**,
  RFID/NFC, GPS, Tools, Settings, About
- Click sound on every enter/exit, distinct effect per place
- HAT switch map shown in notifications and Settings
- Sequential **Auto Scan** (WiFi → BLE → 15 s pause) with live header
  counts and a SCAN indicator; toggle ON scans immediately
- WiFi Packet Monitor spectrum exactly as official ESP32-DIV V2
- **GitHub OTA** direct from this repo's Releases + SD update

## Download / flash

From the [Mark 1.0.0 release](https://github.com/muhammadnabin/Mortal-DIV/releases/tag/mark-1.0.0):

| File | Flash offset | Use |
|---|---|---|
| `Mortal-DIV-Mark1.0.0-NM-CYD-C5.factory.bin` | **0x0** | Full image (bootloader + partitions + app). This one file alone is enough. |
| `Mortal-DIV-Mark1.0.0-NM-CYD-C5.app.bin` | **0x10000** | App only / OTA asset |

## GitHub OTA update (on device)

Tools → Update Firmware → **GitHub OTA** → pick Wi-Fi → the device checks
`muhammadnabin/Mortal-DIV` latest release over HTTPS (CA-bundle verified,
NTP time sync), compares the Mark version, downloads the `.app.bin` asset
(redirects followed), verifies size and the release asset **SHA-256
digest**, writes the inactive OTA slot, and reboots. Same-version
reinstall is offered; older releases are refused. Future updates are
published the same way: a new release tag (e.g. `mark-1.0.1`) with the
`.app.bin` asset is all the device needs.

SD update is also kept: put the app image on the card and use
Tools → Update Firmware → SD Update.

## HAT switch map

Set the NM-RF-HAT switch before entering a feature:

| Switch | Module |
|---|---|
| 1 | IR |
| 2 | PN532 (RFID/NFC) |
| 3 | nRF24 |
| 4 | CC1101 (SubGHz) |
| 5 | 433 MHz RF module |
| 6 | Not connected |

## Features

- **Wi-Fi:** scanner (2.4 + 5 GHz), packet monitor (upstream spectrum),
  deauth detect, probe, hidden SSID, WPS, ARP, captive, karma, wardriver
- **BLE:** scanner (real names, manufacturer labels), spoofer, sniffer,
  jammer, Sour Apple, AirTag, Ducky
- **2.4GHz nRF24:** scanner, jammer, ProtoKill
- **SubGHz CC1101:** replay attack (bigger spectrum, continuous send),
  jammer, jam detector (auto-frequency), brute, saved profiles
- **IR:** record, saved, universal, and **Mortal TV-B-Gone** — 1,630
  worldwide TV power on/off codes, Quick / By Brand / Full,
  stop-on-response (also its own main-menu entry)
- **RFID/NFC** PN532, **GPS**, tools (incl. System Monitor:
  CPU/heap/PSRAM/temp/uptime/SD), settings, serial terminal,
  SD file manager, firmware update (SD + GitHub OTA)

## Build from source

PlatformIO:

```sh
pio run -e nm-cyd-c5
```

Outputs `.pio/build/nm-cyd-c5/firmware.factory.bin` (flash 0x0) and
`firmware.bin` (app, flash 0x10000 / OTA).

## Notes / honest limits

- One nRF24 on the HAT: BLE Jammer / ProtoKill are weaker than
  multi-radio builds.
- Genuine blank RFID UIDs cannot be changed; magic Gen1/Gen2 blanks
  are needed for cloning.
- Rolling-code SubGHz capture is not supported (fixed-code only).
- Use only on devices/networks you own or are authorised to test.

## Licence

MIT. Upstream ESP32-DIV © CiferTech; Mortal DIV port and additions
by Nabin. Keep the LICENSE file with any redistribution.
