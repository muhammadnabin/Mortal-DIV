# Mortal DIV — Mark 1.0.0

<div align="center">

**By Nabin** · Muhammad Nabin (The Tech Mortal)

Mail: muhammadnabin.dev@gmail.com ·
GitHub: [github.com/muhammadnabin](https://github.com/muhammadnabin) ·
Web: Not available yet

**[⚡ Flash from your browser — Mortal Web Flasher](https://mortalwebflasher.pages.dev)**

</div>

Mortal DIV is a full-featured RF / wireless research firmware for the
**NM-CYD-C5 + NM-RF-HAT** only (ESP32-C5, dual-band Wi-Fi 6, BLE 5.3,
16 MB flash + 8 MB PSRAM, 2.8" 240×320 ST7789 resistive touch).

> ⚠️ **Do not flash it on a classic CYD or any other board.** It is built
> for this exact hardware and pin map only.

Based on the upstream [ESP32-DIV V2](https://github.com/cifertech/ESP32-DIV)
feature set by cifertech (MIT, see LICENSE — attribution retained), ported
and heavily reworked for this hardware with a brand-new UI.

---

## ✨ Highlights

- **Brand-new Mortal DIV UI** — Matrix grid background, green theme with
  cyan/yellow glitch-neon accents (red only where functional, e.g. Jam
  Detector), readable text everywhere, animated skull
- **Big-row main menu** with **PREV / OPEN / NEXT** — no scroll dependence
  on the resistive display, every category separate, **no More menu**:
  WiFi, Bluetooth, 2.4GHz, SubGHz, IR Remote, **Mortal TV-B-Gone**,
  RFID/NFC, GPS, Tools, Settings, About
- **Click sound** on every enter/exit, distinct effect per place
- **HAT switch map** shown in notifications and Settings
- **Auto Scan** — sequential WiFi → BLE → 15 s pause, live header counts,
  SCAN indicator, toggle ON scans immediately
- **WiFi Packet Monitor spectrum exactly as official ESP32-DIV V2**
- **GitHub OTA** direct from this repo's Releases + SD update

---

## ⚡ How to flash — which file, which way

Download from the
[Mark 1.0.0 release](https://github.com/muhammadnabin/Mortal-DIV/releases/tag/mark-1.0.0):

| File | Flash offset | When to use it |
|---|---|---|
| `Mortal-DIV-Mark1.0.0-NM-CYD-C5.factory.bin` | **0x0** | **First install / recovery.** Full image (bootloader + partitions + app). **This one file alone is enough** — no separate partition or bootloader file needed. |
| `Mortal-DIV-Mark1.0.0-NM-CYD-C5.app.bin` | **0x10000** | **Update only.** App image for OTA / SD update, or manual app-only flashing on a device that already runs Mortal DIV. |

### Option 1 — Mortal Web Flasher (easiest, anyone can use it)

**👉 [https://mortalwebflasher.pages.dev](https://mortalwebflasher.pages.dev)**

1. Open the link in a Chromium-based browser (desktop Chrome/Edge, or
   Chrome on Android — Web Serial is not available in iOS Safari).
2. Connect the NM-CYD-C5 over USB and pick the serial port.
3. Flash the **factory** `.bin` at offset **0x0** for a first install
   (or pick the firmware from the flasher vault if listed), then reboot.

The flasher can also erase the chip and open a serial terminal.

### Option 2 — esptool (command line)

```sh
# First install / recovery (factory image, offset 0x0)
esptool.py --chip esp32c5 --port COMx write_flash 0x0 Mortal-DIV-Mark1.0.0-NM-CYD-C5.factory.bin

# App-only update (offset 0x10000)
esptool.py --chip esp32c5 --port COMx write_flash 0x10000 Mortal-DIV-Mark1.0.0-NM-CYD-C5.app.bin
```

Replace `COMx` with your port (`/dev/ttyACM0` etc. on Linux/macOS).
Do **not** flash the app bin at 0x0 or the factory bin at 0x10000.

### Option 3 — GitHub OTA (on device, no cable)

Tools → Update Firmware → **GitHub OTA** → pick Wi-Fi → the device checks
`muhammadnabin/Mortal-DIV` latest release over HTTPS (CA-bundle verified,
NTP time sync), compares the Mark version, downloads the `.app.bin`
asset (redirects followed), verifies size and the release asset
**SHA-256 digest**, writes the inactive OTA slot, and reboots.
Same-version reinstall is offered; older releases are refused.
Future updates are published the same way: a new release tag
(e.g. `mark-1.0.1`) with the `.app.bin` asset is all the device needs.

### Option 4 — SD update

Put the app image on the card and use
Tools → Update Firmware → SD Update.

---

## 🎛️ HAT switch map

Set the NM-RF-HAT switch **before** entering a feature (one module at a
time). The firmware names the exact switch number in its notifications.

| Switch | Module | Used by |
|---|---|---|
| 1 | IR | IR Remote, Mortal TV-B-Gone |
| 2 | PN532 | RFID/NFC |
| 3 | nRF24 | 2.4GHz scanner / jammer / ProtoKill |
| 4 | CC1101 | SubGHz replay / jammer / jam detector / brute |
| 5 | 433 MHz RF module | 433 MHz RF features |
| 6 | Not connected | — |

---

## ✅ What can be used / ❌ what cannot

Mark 1.0.0 is **build-verified**; the latest fix round is still being
confirmed on real hardware, so treat "Included" as present in the
firmware, not a guarantee for every environment.

### ✅ Included

| Area | Features |
|---|---|
| **Wi-Fi** | Scanner (2.4 + 5 GHz), Packet Monitor (upstream spectrum), deauth detect, probe, hidden SSID, WPS, ARP, captive, karma, wardriver |
| **Bluetooth / BLE** | Scanner (real names, manufacturer labels), spoofer, sniffer, jammer, Sour Apple, AirTag, Ducky |
| **2.4GHz nRF24** | Scanner, jammer, ProtoKill |
| **SubGHz CC1101** | Replay attack (bigger spectrum, continuous send), jammer, jam detector (auto-frequency), brute, saved profiles |
| **IR** | Record, saved, universal remote |
| **Mortal TV-B-Gone** | 1,630 worldwide TV power on/off codes, Quick / By Brand / Full, stop-on-response; also its own main-menu entry. Separate project: [Mortal-TV-B-Gone](https://github.com/muhammadnabin/Mortal-TV-B-Gone) |
| **RFID/NFC** | PN532 read/write/clone flows |
| **GPS** | GPS screens (needs a GNSS module on the header) |
| **Tools** | System Monitor (CPU/heap/PSRAM/temp/uptime/SD), serial terminal, SD file manager |
| **Update** | GitHub OTA (SHA-256 verified) + SD update |
| **UI / system** | Auto Scan with live header counts, Settings, About, click sounds, animated skull |

### ⚠️ Limited — works, but with honest limits

| Item | Limit |
|---|---|
| BLE Jammer / ProtoKill | Only **one nRF24** on the HAT, so these are weaker than multi-radio builds |
| SubGHz replay | **Fixed-code only** — see below |
| RFID cloning | Needs **magic Gen1/Gen2 blanks** — see below |
| TV-B-Gone sweep | Stop as soon as the TV reacts; sending a power toggle twice can turn it back on |
| Hardware | **NM-CYD-C5 + NM-RF-HAT only** — no classic CYD, no other boards |
| One module at a time | The HAT switch selects a single module; set it before entering a feature |

### ❌ Not supported / not usable

| Item | Why |
|---|---|
| Rolling-code SubGHz capture/replay | Not supported — fixed-code capture only |
| Changing a genuine blank RFID UID | Impossible on genuine blanks; magic blanks required |
| Deauther / Probe Flood AP-start | Unchanged from upstream port and may still not start correctly on this hardware — not claimed as working |
| Web OTA | Removed — updates are GitHub OTA or SD only |
| Other boards / pin maps | Firmware is built for NM-CYD-C5 + NM-RF-HAT only |

> Use only on devices/networks you own or are authorised to test.

---

## 🛠️ Build from source

PlatformIO:

```sh
pio run -e nm-cyd-c5
```

Outputs `.pio/build/nm-cyd-c5/firmware.factory.bin` (flash 0x0) and
`firmware.bin` (app, flash 0x10000 / OTA).

---

## 📜 Licence & credits

MIT. Upstream [ESP32-DIV](https://github.com/cifertech/ESP32-DIV)
© CiferTech; Mortal DIV port, UI and additions **by Nabin**.
Keep the LICENSE file with any redistribution.
