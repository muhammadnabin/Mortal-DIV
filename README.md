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

## 📱 App usage — every option, what it does, how to use it

**Navigation:** the main menu shows 5 big rows at a time. Use the big
**PREV / NEXT** buttons to move, **OPEN** (or tap a row) to enter, and
the on-screen **Back / Exit** button to return. Swipe also works but is
never required on this resistive display. Set the NM-RF-HAT switch
**before** entering a feature — the firmware notification names the exact
switch number. Header counts show live WiFi/BLE totals from Auto Scan.

> Use attack/jam/spoof features only on devices and networks you own or
> are authorised to test.

### 1. WiFi — 2.4 + 5 GHz, no HAT switch (built-in ESP32-C5 radio)

| Option | What it does | How to use |
|---|---|---|
| Packet Monitor | Live WiFi packet activity on a channel, spectrum **exactly as official ESP32-DIV V2** (mirrored waterfall + area graph) | Pick channel with Ch−/Ch+, watch Packet count + spectrum, Exit to stop |
| Beacon Spammer | Broadcasts many fake WiFi network names (beacons) | Start, watch sent count, Stop/Exit |
| WiFi Deauther | Sends deauthentication frames to a selected network/client | Scan, select target, start, stop. ⚠️ AP-start path unchanged, may not start correctly — see limits |
| Probe Request Flood | Floods probe requests with random SSIDs | Start, Stop/Exit. ⚠️ Same AP-start limit as above |
| Deauth Detector | Listens for deauth frames and alerts on attacks nearby | Leave running; alert + count shown when detected |
| WiFi Scanner | Lists nearby APs on 2.4 + 5 GHz with channel/RSSI/security | Scan, scroll list, tap for details, rescan |
| Captive Portal | Hosts a portal AP + page for authorised testing | Configure SSID, start portal, view connected clients/log, stop |
| Hidden SSID Revealer | Reveals hidden network names from probe responses | Scan and wait for hidden SSIDs to be unmasked |
| WPS Scanner | Finds APs advertising WPS | Scan, review WPS-enabled list |
| ARP Scanner | Discovers hosts on the connected local network | Join network first if prompted, scan, review IP/MAC list |
| Karma Attack | Answers probe requests by impersonating remembered SSIDs | Start, watch clients, stop. Authorised testing only |

### 2. Bluetooth — BLE, no HAT switch (built-in BLE 5.3)

| Option | What it does | How to use |
|---|---|---|
| BLE Jammer | 2.4 GHz interference aimed at BLE channels (uses nRF24, **Switch 3**) | Set Switch 3, start, Exit stops instantly. One nRF24 = weaker |
| BLE Spoofer | Advertises spoofed BLE device identities | Pick profile, start advertising, stop |
| Sour Apple | Apple proximity-pairing popup spam (authorised testing) | Start, stop with Exit |
| AirTag Spoofer | Advertises a fake AirTag-style beacon | Start/stop advertising |
| AirTag Sniffer | Detects AirTag / Find My style beacons nearby | Scan, review detected tags + RSSI |
| Sniffer | Raw BLE advertisement sniffer | Scan, review live advertisements |
| BLE Scanner | Lists BLE devices with real names / manufacturer labels + RSSI | Scan, scroll, tap device for details; header count updates |
| BLE Rubber Ducky | BLE HID keyboard payloads (Ducky scripts from SD) | Pair from target, pick script, run. Own devices only |
| Skimmer Detect | Flags known Bluetooth skimmer signatures (e.g. HC-05 style) | Scan near pumps/terminals, review flagged devices |

### 3. 2.4GHz — nRF24, **Switch 3**

| Option | What it does | How to use |
|---|---|---|
| Scanner | 128-channel 2.4 GHz spectrum/channel activity (upstream graph) | Watch channel bars, Exit to stop |
| Proto Kill | Protocol-aware 2.4 GHz disruption (one radio = weaker) | Start, Exit stops |
| ESB Sniffer | Sniffs Enhanced ShockBurst packets (mice/keyboards/drones) | Scan, review captured addresses/payloads |
| ESB Replay | Replays captured ESB packets | Capture first, select packet, replay |
| MouseJack Scan | Finds vulnerable wireless mouse/keyboard dongles | Scan, review found devices |
| MouseJack Inject | Injects keystrokes into a found vulnerable dongle | Select device, pick payload, inject. Own devices only |

### 4. SubGHz — CC1101, **Switch 4** (separate 433 MHz RF module is Switch 5)

The NM-RF-HAT carries **two different RF paths side by side**: the
**CC1101** transceiver (Switch 4, multi-band SubGHz) and a **separate
433 MHz RF module** (Switch 5). They are not the same module — set the
switch for the path you want before entering.

| Option | What it does | How to use |
|---|---|---|
| Replay Attack | Capture a fixed-code SubGHz remote signal, then replay it; bigger spectrum waterfall | Set frequency (e.g. 434.42 MHz), hold remote button to capture, tap **SEND** to replay, Freq−/Freq+ to tune |
| SubGHz Jammer | Continuous SubGHz carrier on a chosen frequency, preset chips incl. 434.42 MHz | Pick frequency/mode, GRAB/start, Exit stops TX instantly |
| De Bruijn / Brute | Brute-force fixed-code sequences (bits/pulse/protocol/count configurable) | Set freq/bits/pulse/protocol, start, stop any time |
| Jamming Detector | Auto-scans frequencies and alerts on sustained jamming (red alert, no fixed frequency) | Leave running; it calibrates, then shows freq/RSSI/duty on detection |
| Saved Profile | Saved SubGHz captures/profiles to re-send | Pick profile, send, or delete |

### 5. IR Remote — **Switch 1**

| Option | What it does | How to use |
|---|---|---|
| Record | Learn an IR remote button | Point remote at receiver, press button, name/save |
| Saved Profile | Send previously recorded IR codes | Pick profile/button, tap to send |
| Universal Controller | Built-in universal remote code sets (TV/AC/etc.) | Pick device type/brand, use on-screen buttons |
| Mortal TV-B-Gone | See below — also inside IR menu | — |

### 6. Mortal TV-B-Gone — **Switch 1**, direct from main menu

Sweeps **1,630 worldwide TV power on/off IR codes** (common brands
first, safe ~210 ms gap so no TV misses). **Quick** = most common codes,
**Full** = all sendable codes, **By Brand** = pick one of 32 brands.
Progress shows x/total + brand/model + ETA. **Tap anywhere to STOP the
moment the TV reacts** — a power toggle sent twice can turn it back on.
Separate project: [Mortal-TV-B-Gone](https://github.com/muhammadnabin/Mortal-TV-B-Gone).

### 7. RFID / NFC — PN532, **Switch 2**

| Option | What it does | How to use |
|---|---|---|
| Card Reader | Read card UID/type/data | Hold card to PN532, read result |
| Card Clone | Clone a read card to a blank | Read source, place blank, write. Magic Gen1/Gen2 blank required for UID |
| Erase | Wipe a writable card/blank | Place card, confirm erase |
| Dump | Dump card memory sectors | Hold card, save/view dump |
| Decode Access | Decode access-control card formats | Read card, view decoded fields |
| Jam Reader | Interfere with a nearby reader (authorised testing) | Start, Exit stops |
| Tag Disrupt | Disrupt tag communication | Start, Exit stops |
| Disrupt Emulate | Emulate while disrupting | Start, Exit stops |

### 8. GPS — GNSS module on header (no HAT switch)

| Option | What it does | How to use |
|---|---|---|
| Wardriver | Logs WiFi APs with GPS position to SD | Connect GNSS, start drive, stop to save log |
| Satellite Scanner | Shows satellites, fix, position | Open sky view, wait for fix, read coordinates |

### 9. Tools — no HAT switch

| Option | What it does | How to use |
|---|---|---|
| Serial Monitor | USB/UART serial terminal | Connect, view/send serial text |
| Update Firmware | **GitHub OTA** (latest release, SHA-256 verified) or **SD Update** | Pick source, join Wi-Fi for OTA, confirm, device reboots updated |
| Touch Calibrate | Recalibrate resistive touch | Tap each target point |
| Touch Test | Verify touch coordinates | Tap/drag and check readout |
| SD File Manager | Browse SD card files | Navigate folders, view/delete files |
| System Monitor | Live CPU/heap/largest block/PSRAM/temp/uptime/SD/battery | Open and watch; Back to exit |

### 10. Settings

| Option | What it does |
|---|---|
| Brightness | Display backlight level |
| NeoPixel | Onboard LED on/off + brightness (solid green) |
| Auto Scan | Background sequential WiFi → BLE scan, live header counts; ON scans immediately |
| Speaker | Click/effect sounds on/off |
| HAT Switches | On-screen switch map (1 IR, 2 PN532, 3 nRF24, 4 CC1101, 5 433 MHz RF, 6 not connected) |

Theme is fixed Matrix green (cyan/yellow glitch accents, red only where
functional) — there is no accent-colour option.

### 11. About

Mortal DIV, Mark version, **By Nabin**, mail
muhammadnabin.dev@gmail.com, github.com/muhammadnabin, web
"Not available yet", board NM-CYD-C5 + NM-RF-HAT.

---

## 🔧 Device hardware support

**This stack only — NM-CYD-C5 + NM-RF-HAT.** Do not flash on a classic
CYD or any other board; pin map and drivers are built for exactly this.

| Part | Support |
|---|---|
| MCU | ESP32-C5, dual-band Wi-Fi 6 (2.4 + 5 GHz), BLE 5.3 |
| Memory | 16 MB flash, 8 MB PSRAM |
| Display | 2.8" 240×320 ST7789, resistive touch, microSD |
| Switch 1 | IR transmitter/receiver |
| Switch 2 | PN532 RFID/NFC (I2C) |
| Switch 3 | nRF24L01+ 2.4 GHz (one radio) |
| Switch 4 | CC1101 SubGHz transceiver |
| Switch 5 | Separate 433 MHz RF module (beside the CC1101, not the same module) |
| Switch 6 | Not connected |
| Header | GNSS/GPS module, speaker, WS2812 NeoPixel |
| Power | USB / battery, brownout-aware power caps |

One HAT module at a time (hardware RF switch) — set the switch before
entering a feature.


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
