# Changelog — Mortal DIV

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
