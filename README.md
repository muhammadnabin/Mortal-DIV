# Mortal DIV — Mark 1.0.0

<div align="center">

**Built by Nabin** · Muhammad Nabin (The Tech Mortal)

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

See LICENSE and NOTICE for the licence terms that apply to this
firmware and its third-party components.

---

## ✨ Highlights

- **Brand-new Mortal DIV UI** — Matrix grid background, green theme with
  cyan/yellow glitch-neon accents (red only where functional, e.g. Jam
  Detector), readable text everywhere, animated skull
- **Big-row main menu** with **PREV / OPEN / NEXT** — no scroll dependence
  on the resistive display, every category separate, **no More menu**:
  WiFi, Bluetooth, 2.4GHz, SubGHz, RF433, IR Remote, **Mortal TV-B-Gone**,
  RFID/NFC, GPS, Tools, Settings, About
- **Click sound** on every enter/exit, distinct effect per place
- **HAT switch map** shown in notifications and Settings
- **Auto Scan** — sequential WiFi → BLE → 15 s pause, live header counts,
  SCAN indicator, toggle ON scans immediately
- **WiFi Packet Monitor** — mirrored waterfall + area-graph spectrum
- **GitHub OTA** direct from this repo's Releases (exact NM-CYD-C5
  app asset, SHA-256 digest **REQUIRED** — fail-closed) + SD update
- **Settings → SD Backup** — export/import settings + touch
  calibration (`/config/settings-export.json`), validated before apply
- **Tools → System Monitor** — 12 live diagnostics (heap, stack,
  PSRAM, temp, last reset reason, uptime, SD, battery)

---

## ⚡ How to flash — which file, which way

Download from the
[Mark 1.0.0 release](https://github.com/muhammadnabin/Mortal-DIV/releases/tag/mark-1.0.0):

| File | Flash offset | When to use it |
|---|---|---|
| `Mortal-DIV-Mark1.0.0-NM-CYD-C5.factory.bin` | **0x0** | **First install / recovery.** Full image (bootloader + partitions + app). **This one file alone is enough** — no separate partition or bootloader file needed. |
| `Mortal-DIV-Mark1.0.0-NM-CYD-C5.app.bin` | **0x10000** (manual flash only — see slot caveat) | **Update only.** App image for GitHub OTA, for SD update (renamed to `firmware.bin`, see Option 4), or for manual app-only flashing. It contains no bootloader or partition table. |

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

> ⚠️ **App-only slot caveat:** manual flashing at **0x10000** writes
> only the `app0` slot (0x10000, 6 MB) of the current 16 MB partition
> layout (`custom_16Mb.csv`: `app0` 0x10000 + `app1` 0x610000, 6 MB
> each). It does **not** update the bootloader, partition table or
> OTA boot selection (`otadata`). Use it only on a device that
> already runs Mortal DIV with this exact partition layout **and**
> is currently booting from `app0`; if the device last booted from
> `app1`, or it runs an older/different partition layout, an
> app-only flash at 0x10000 may not boot at all — flash the
> **factory** image at 0x0 instead. GitHub OTA and SD update do not
> have this problem: they write whichever slot is inactive and
> switch the boot selection for you.

### Option 3 — GitHub OTA (on device, no cable)

Tools → Update Firmware → **GitHub OTA** → saved Wi-Fi auto-connects (first time: big-row list, tap select, tap again/Open; password screen shows SSID with SHOW/HIDE; credentials saved in NVS only, **Change Wi-Fi** clears them) → NTP with HTTP-date/build-date fallback → the device checks
the **latest** (non-draft, non-prerelease) release of
`muhammadnabin/Mortal-DIV` over HTTPS (CA-bundle verified, NTP time
sync), compares the Mark version in the release **tag**
(e.g. `mark-1.0.1`) with the running firmware, downloads the exact
NM-CYD-C5 app asset — the asset whose name contains `NM-CYD-C5` and
ends in `.app.bin` (redirects followed) — checks the size
(100 KB – 6 MB slot limit), writes the inactive OTA slot, and
reboots. Same-version reinstall is offered; older releases are refused.

Exact OTA rules and limits:

- Publish **exactly one** NM-CYD-C5 app asset per release, named
  `Mortal-DIV-Mark<version>-NM-CYD-C5.app.bin`. Only an asset whose
  name contains `NM-CYD-C5` **and** ends in `.app.bin` is ever
  selected — another board's `.app.bin` in the same release is
  ignored, never installed. (The board name inside the image is
  still not verified, so never name a wrong-board image as the
  NM-CYD-C5 asset.)
- The **SHA-256 digest is REQUIRED (fail-closed)**: GitHub must
  provide a well-formed `sha256:<64 hex>` digest for the asset in
  the release API response. No digest, or a malformed one, means
  **no install** — the device refuses the unverified OTA before
  downloading. A digest mismatch after download aborts the update
  before reboot.
- OTA updates the app slot only. It cannot change the bootloader or
  partition table; a release that needs a new partition layout must
  be installed with the factory image at 0x0.
- Robust connection handling: 20 s connect/read timeouts and a 30 s
  TLS handshake timeout (the old implicit 5 s connect timeout caused
  `GitHub HTTP -1` on slow links), DNS pre-check for
  `api.github.com`/`github.com` with a public-DNS (1.1.1.1) retry,
  heap report, and up to 3 API attempts
  (`releases/tags/mark-1.0.0`, then `releases/latest`, then the tag
  again) with fresh CA-verified TLS clients. The screen shows each
  stage, the HTTP code and the mbedTLS error; error screens stay up
  until Back is tapped.
- If the API is unreachable or rate-limited (unauthenticated GitHub
  API allows 60 requests/hour per IP), OTA falls back to
  `github.com`: the release expanded-assets page provides the asset
  SHA-256 digest and the download uses the direct
  `releases/download/mark-1.0.0/Mortal-DIV-Mark1.0.0-NM-CYD-C5.app.bin`
  URL — still CA-verified TLS, digest still REQUIRED and verified
  after download. Download connect failures are retried (API asset
  URL first, then the direct URL).
- OTA memory mode: before the TLS check the device stops BLE
  advertising/scanning, drops BLE peers, pauses background radio
  scans, frees the Wi-Fi scan list, and allocates TLS buffers from
  PSRAM instead of the fragmented internal heap (the old internal
  allocation failed with `TLS -0x7F00 Memory allocation failed`
  when the largest internal block was ~30 KB). The screen shows
  heap / largest block / PSRAM before the check. The stock
  allocator is restored when OTA exits.
- A device running firmware with the old broken OTA cannot fetch
  this fix over OTA: flash the factory image at 0x0 (or the app
  image / SD `firmware.bin`) once by cable/SD, after which GitHub
  OTA works from the device.
- On-screen keyboard: one tap = one character; the `<` key and the
  Del button delete exactly one character per tap, and holding
  delete repeats one character at a time after a short delay.

### Option 4 — SD update

1. Download the **`.app.bin`** asset (not the factory image).
2. **Rename it to exactly `firmware.bin`** and copy it to the **root**
   of the SD card — the device looks for `/firmware.bin` only; any
   other name or folder is not found.
3. On the device: Tools → Update Firmware → **SD Update** → Start.

The device validates that `firmware.bin` is a real app image
(100 KB – 6 MB) before writing the inactive OTA slot; a factory
image renamed to `firmware.bin` is rejected. No SHA-256 check is
performed on the SD path — only use a file you downloaded yourself
from the release above.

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
| 5 | 433 MHz RF module | RF433 capture / replay (main menu) |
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
| Packet Monitor | Live WiFi packet activity on a channel (mirrored waterfall + area-graph spectrum) | Pick channel with Ch−/Ch+, watch Packet count + spectrum, Exit to stop |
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
| Scanner | 128-channel 2.4 GHz spectrum/channel activity graph | Watch channel bars, Exit to stop |
| Proto Kill | Protocol-aware 2.4 GHz disruption (one radio = weaker) | Start, Exit stops |
| ESB Sniffer | Sniffs Enhanced ShockBurst packets (mice/keyboards/drones) | Scan, review captured addresses/payloads |
| ESB Replay | Replays captured ESB packets | Capture first, select packet, replay |
| MouseJack Scan | Finds vulnerable wireless mouse/keyboard dongles | Scan, review found devices |
| MouseJack Inject | Injects keystrokes into a found vulnerable dongle | Select device, pick payload, inject. Own devices only |

### 4. SubGHz — CC1101, **Switch 4**

All SubGHz features below run on the **CC1101** transceiver
(**Switch 4**). The HAT also carries a separate 433 MHz RF module on
**Switch 5** with its own **RF433** main-menu option (below); the
CC1101 SubGHz features will not work with the switch left on 5.

| Option | What it does | How to use |
|---|---|---|
| Replay Attack | Capture a fixed-code SubGHz remote signal, then replay it; bigger spectrum waterfall | Set frequency (e.g. 434.42 MHz), hold remote button to capture, tap **SEND** to replay, Freq−/Freq+ to tune |
| SubGHz Jammer | Continuous SubGHz carrier on a chosen frequency, preset chips incl. 434.42 MHz | Pick frequency/mode, GRAB/start, Exit stops TX instantly |
| De Bruijn / Brute | Brute-force fixed-code sequences (bits/pulse/protocol/count configurable) | Set freq/bits/pulse/protocol, start, stop any time |
| Jamming Detector | Auto-scans frequencies and alerts on sustained jamming (red alert, no fixed frequency) | Leave running; it calibrates, then shows freq/RSSI/duty on detection |
| Saved Profile | Saved SubGHz captures/profiles to re-send | Pick profile, send, or delete |

### 5. RF433 — 433 MHz OOK/ASK, **Switch 5**, direct from main menu

Dedicated fixed-frequency 433 MHz module on Switch 5 (NM-CYD-C5
GPIO8 TX / GPIO9 RX via the HAT switch; manual "M5 Pin 22/27" are
logical M5 names, not this board's GPIOs). Set **only Switch 5 ON**,
open **RF433**, and hold a fixed/learning-code remote button (for
example an EV1527/PT2262 A/B/C key fob) near the HAT. The capture
screen shows live RX edge activity plus the decoded code in decimal,
hex and binary, with bits, protocol, pulse and repeat/confidence
count. **SEND** replays the current code, **SAVE** opens the profile
form (label it A/B/C/custom, then SAVE), and **CLEAR** clears only
the current capture.

- **SAVED** — persistent profiles (SD `/rf433/profiles.bin` primary,
  NVS fallback/mirror): select, send, edit/rename, delete (tap DELETE
  twice), or create a new manual profile.
- **HIST** — recent captures with dedupe and seen-count (SD
  `/rf433/history.bin` primary, NVS fallback/mirror): select, send,
  save as a profile, delete one, or clear all (tap CLEAR twice).
- **MANUAL** — create/edit a profile by decimal or hex code, bits,
  protocol (1-12), pulse (50-2000 us) and repeat count (1-20), with
  validation before save/send. EV1527/PT2262 is normally 24 bits,
  protocol 1, about 350 us. Tap a field to select it, tap it again
  to type, or use **- / +** for numeric fields.
- **DIAG** — Switch 5, RX/TX pins, pull mode, live level/idle time,
  edge count/rate, filtered glitches, sync gaps, frames OK/fail and
  the last decode failure reason. **No edges** while holding the
  remote means check only-Switch-5-ON, module power/routing and the
  remote battery; **edges but no decode** means signal reaches GPIO9
  but timing/noise is the problem. Diagnostics also has a temporary
  GPIO8 RX pin test and board/internal pull-up toggle; leaving
  Diagnostics restores the proven RX GPIO9 / TX GPIO8 routing.

Honest limits: the Switch 5 module provides fixed ~433 MHz digital
OOK data only, so RF433 has **no frequency tuning, RSSI or spectrum**
(those remain CC1101 SubGHz functions on Switch 4). Fixed/learning
codes only — rolling code is not supported, and RF433 has no jammer
or brute-force mode.

### 6. IR Remote — **Switch 1**

| Option | What it does | How to use |
|---|---|---|
| Record | Learn an IR remote button | Point remote at receiver, press button, name/save |
| Saved Profile | Send previously recorded IR codes | Pick profile/button, tap to send |
| Universal Controller | Built-in universal remote code sets (TV/AC/etc.) | Pick device type/brand, use on-screen buttons |
| Mortal TV-B-Gone | See below — also inside IR menu | — |

### 7. Mortal TV-B-Gone — **Switch 1**, direct from main menu

The built-in database holds **1,630 TV power on/off IR entries**;
**1,587** of them are sendable in a sweep. **Quick** sweeps **407**
common-brand codes, **Full** sweeps all **1,587** sendable codes, and
**By Brand** picks one of 32 brands (common brands first, safe
~210 ms gap so no TV misses).
Progress shows x/total + brand/model + ETA. **Tap anywhere to STOP the
moment the TV reacts** — a power toggle sent twice can turn it back on.
Separate project: [Mortal-TV-B-Gone](https://github.com/muhammadnabin/Mortal-TV-B-Gone).

### 8. RFID / NFC — PN532, **Switch 2**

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

### 9. GPS — GNSS module on header (no HAT switch)

| Option | What it does | How to use |
|---|---|---|
| Wardriver | Logs WiFi APs with GPS position to SD | Connect GNSS, start drive, stop to save log |
| Satellite Scanner | Shows satellites, fix, position | Open sky view, wait for fix, read coordinates |

### 10. Tools — no HAT switch

| Option | What it does | How to use |
|---|---|---|
| Serial Monitor | USB/UART serial terminal | Connect, view/send serial text |
| Update Firmware | **GitHub OTA** (latest release, exact NM-CYD-C5 app asset; SHA-256 digest **REQUIRED**, fail-closed) or **SD Update** (`/firmware.bin`) | Pick source, join Wi-Fi for OTA, confirm, device reboots updated |
| Touch Calibrate | Recalibrate resistive touch | Tap each target point |
| Touch Test | Verify touch coordinates | Tap/drag and check readout |
| SD File Manager | Browse SD card files | Navigate folders, view/delete files |
| System Monitor | 12 live diagnostics: firmware, CPU MHz, free heap, largest block, stack free, PSRAM free/total, flash size, chip temp, last reset reason (power-on/panic/brownout/…), uptime, SD card, battery (USB / n/a — no battery ADC, no invented %) | Open and watch (refreshes every second; one-line `[diag]` snapshot on serial for bug reports); Back/Exit to leave |

### 11. Settings

| Option | What it does |
|---|---|
| Brightness | Display backlight level |
| NeoPixel | Onboard LED on/off + brightness (solid green) |
| Auto Scan | Background sequential WiFi → BLE scan, live header counts; ON scans immediately |
| Speaker | Click/effect sounds on/off |
| HAT Switches | On-screen switch map (1 IR, 2 PN532, 3 nRF24, 4 CC1101, 5 433 MHz RF, 6 not connected) |
| SD Backup | Export current settings + touch calibration to `/config/settings-export.json`, or import it back. Import validates the whole file (incl. board profile for calibration) before applying anything — a missing/corrupt/foreign-board file changes nothing; on success values are applied immediately and saved to SD + NVS |

Theme is fixed Matrix green (cyan/yellow glitch accents, red only where
functional) — there is no accent-colour option.

> **Upgrade note — settings reset once:** the NVS namespace was
> renamed for Mortal DIV, so settings/touch calibration stored
> **only** in the old NVS reset once on upgrade to this firmware.
> Settings on SD (`/config/settings.json`), when present, still
> load; otherwise recalibrate touch once when prompted and re-set
> your preferences (use Settings → SD Backup afterwards).

### 12. About

Mortal DIV, Mark version, **Built by Nabin**, mail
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
| Switch 5 | Separate 433 MHz RF module — RF433 capture/replay, saved profiles, history, manual entry, diagnostics |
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
| **Wi-Fi** | Scanner (2.4 + 5 GHz), Packet Monitor spectrum, deauth detect, probe, hidden SSID, WPS, ARP, captive, karma, wardriver |
| **Bluetooth / BLE** | Scanner (real names, manufacturer labels), spoofer, sniffer, jammer, Sour Apple, AirTag, Ducky |
| **2.4GHz nRF24** | Scanner, jammer, ProtoKill |
| **SubGHz CC1101** | Replay attack (bigger spectrum, continuous send), jammer, jam detector (auto-frequency), brute, saved profiles |
| **RF433 Switch 5** | EV1527/PT2262-style fixed-code capture with live edge/decode diagnostics, decimal/hex/binary readout, saved profiles, capture history, manual entry/edit and replay |
| **IR** | Record, saved, universal remote |
| **Mortal TV-B-Gone** | 1,630-entry TV power database; **Full 1,587** sendable codes, **Quick 407**, By Brand (32 brands), stop-on-response; also its own main-menu entry. Separate project: [Mortal-TV-B-Gone](https://github.com/muhammadnabin/Mortal-TV-B-Gone) |
| **RFID/NFC** | PN532 read/write/clone flows |
| **GPS** | GPS screens (needs a GNSS module on the header) |
| **Tools** | System Monitor diagnostics (firmware/CPU/heap/largest block/stack/PSRAM/flash/temp/last reset/uptime/SD/battery), serial terminal, SD file manager |
| **Update** | GitHub OTA (exact NM-CYD-C5 app asset; SHA-256 digest REQUIRED, fail-closed) + SD update (`/firmware.bin`) |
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
| Switch 5 (433 MHz RF module) | RF433 fixed/learning-code capture/replay with profiles/history/manual/diagnostics; fixed ~433 MHz digital OOK only (no tuning/RSSI/spectrum — CC1101 SubGHz stays on Switch 4) |

### ❌ Not supported / not usable

| Item | Why |
|---|---|
| Rolling-code SubGHz capture/replay | Not supported — fixed-code capture only |
| Changing a genuine blank RFID UID | Impossible on genuine blanks; magic blanks required |
| Deauther / Probe Flood AP-start | May still not start correctly on this hardware — not claimed as working |
| Web OTA | Removed — updates are GitHub OTA or SD only |
| Other boards / pin maps | Firmware is built for NM-CYD-C5 + NM-RF-HAT only |

> Use only on devices/networks you own or are authorised to test.

---

## 🛠️ Build from source

PlatformIO (see `DEPENDENCIES.md` for the pinned platform, framework
and library versions; CI builds the same environment):

```sh
pio run -e nm-cyd-c5
```

Outputs `.pio/build/nm-cyd-c5/firmware.factory.bin` (flash 0x0) and
`firmware.bin` (the app image — release asset
`Mortal-DIV-Mark1.0.0-NM-CYD-C5.app.bin`; manual flash 0x10000 with
the slot caveat above, or rename to `/firmware.bin` for SD update).
`version.json` is the release manifest (version, tag, asset names,
offsets, board); `scripts/release_check.py` validates a release
before publishing.

---

## 📜 Licence & credits

Mortal DIV is **not** MIT-licensed as a whole. The Mortal DIV
additions and the AGPL-derived TV code database are under
**AGPL-3.0-or-later** (full text in `LICENSE`); other components keep
their own licences (MIT, BSD, Apache-2.0, LGPL, GPL, CC0 — see
`NOTICE` for the component list and the notices that must be kept).
Keep `LICENSE` and `NOTICE` with any redistribution, and see the
known licence-compatibility note in `NOTICE` before redistributing
built firmware.
