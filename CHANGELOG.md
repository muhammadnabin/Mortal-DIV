# Changelog — Mortal DIV

## Mark 1.0.0 — RF433 watchdog fix (2026-12-22)

- Entering RF433 restarted the device (task watchdog). Root cause:
  manual/Bruce "M5 Pin 22/27" were used as raw GPIOs; on NM-CYD-C5
  GPIO27 is the WS2812 LED, so the RCSwitch ISR stormed on LED/noise
  edges while the feature loop never yielded. RF433 now uses the
  HAT shared pair GPIO8 TX / GPIO9 RX (same as IR), arms the ISR
  after drawing, detaches it on exit (GPIO9 restored as CS idle-high),
  and the loop delays 5 ms per pass to feed the watchdog.

## Mark 1.0.0 — OTA TLS memory fix (2026-12-22)

- GitHub OTA `TLS -0x7F00 SSL - Memory allocation failed` fix
  (heap free 53K / largest internal block 30K, DNS OK): prebuilt
  libs allocate mbedTLS internally with 16 KB SSL buffers, but by
  OTA time BLE (init-once, Auto Scan), WiFi STA and scan results
  fragment the internal heap. OTA memory mode stops BLE adv/scan,
  drops peers, pauses background scans, frees the Wi-Fi scan list,
  and points mbedTLS allocation at PSRAM for the OTA flow only
  (runtime equivalent of CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC;
  restored on exit, internal fallback if PSRAM absent). Heap /
  largest block / PSRAM shown on screen; release JSON/asset page
  parsing reads in 512-byte chunks instead of char-by-char.

## Mark 1.0.0 — OTA/keyboard fix (2026-12-22)

- GitHub OTA `HTTP -1` fix: 20 s connect/read + 30 s TLS handshake
  timeouts (implicit 5 s connect timeout was the root cause), DNS
  pre-check with public-DNS retry, heap report, 3 API attempts
  (tag → latest → tag) with fresh TLS clients, mbedTLS error shown,
  error screens wait for Back, github.com expanded-assets digest +
  direct asset URL fallback (SHA-256 still REQUIRED, fail-closed),
  download retries. Devices on the old OTA need one cable/SD flash
  to receive this fix.
- Keyboard: edge-triggered keys; `<`/Del delete one character per
  tap (was wiping the whole text while held), controlled long-press
  repeat (450 ms delay, then 1 char / 120 ms).

## Mark 1.0.0 — 2026-12-22

First Mortal DIV release for NM-CYD-C5 + NM-RF-HAT (ESP32-C5,
16 MB flash, 8 MB PSRAM, 2.8" 240×320 ST7789 resistive touch).

- Brand-new Mortal DIV UI: Matrix grid, green theme with cyan/yellow
  glitch-neon accents, big-row main menu with PREV / OPEN / NEXT,
  no More menu (WiFi, Bluetooth, 2.4GHz, SubGHz, IR Remote,
  Mortal TV-B-Gone, RFID/NFC, GPS, Tools, Settings, About).
- WiFi (2.4 + 5 GHz), BLE, nRF24 2.4GHz, CC1101 SubGHz, IR,
  PN532 RFID/NFC, GPS, Tools (incl. System Monitor), Settings,
  Auto Scan with live header counts, click sounds.
- Mortal TV-B-Gone: 1,630-entry database, Full sweep 1,587 sendable
  codes, Quick sweep 407, By Brand (32 brands).
- Updates: GitHub OTA from `muhammadnabin/Mortal-DIV` releases —
  exact NM-CYD-C5 app asset only, SHA-256 digest REQUIRED
  (fail-closed: no/malformed digest = no install) — and SD update
  from `/firmware.bin`; 16 MB partition layout with two 6 MB OTA
  slots (`custom_16Mb.csv`).
- Settings → SD Backup (export/import
  `/config/settings-export.json`, validated before apply);
  Tools → System Monitor with 12 live diagnostics incl. last
  reset reason. Built by Nabin.
- Upgrade note: NVS namespace renamed — settings/touch
  calibration stored only in the old NVS reset once on upgrade
  (SD `/config/settings.json`, when present, still loads).
- Known limits: Switch 5 (433 MHz RF module) has no dedicated
  feature yet; SubGHz replay is fixed-code only; Deauther / Probe
  Flood AP-start is not claimed as working; one nRF24 radio only.
  See README "What can be used / what cannot".
- Licence: AGPL-3.0-or-later for Mortal DIV additions and
  AGPL-derived parts; third-party components keep their own
  licences — see LICENSE and NOTICE.
