# TV-B-Gone merged codes (standalone, not yet integrated)

Prepared 2026-12-22 for NM-CYD-C5 + NM-RF-HAT (IR = HAT switch 1). Firmware src/ untouched.

## Files
- `tvbgone_world_codes.h` — Bruce `WORLD_IR_CODES.h` verbatim (AGPL-3.0, attribution in file), derived from Mitch Altman/Limor Fried TV-B-Gone WORLDcodes. NA 137 + EU 134 + UniversalParsed 49 + UniversalRaw 13 = **333 entries**, upstream-deduplicated 2026.
- `tvbgone_flipper_modern.h` — Flipper-IRDB (CC0) TVs/ power codes: 406 files / 123 brands scanned, deduped to **109 entries** (76 parsed + 33 raw) across **66 brands**.

Total merged sweep entries: **442** (cross-source duplicates possible between Part 1 and Part 2; sending a duplicate power-toggle twice can turn TV back on — integration should dedup by decoded timing or send Part 2 first and stop-on-response).

## Brands (Part 2)
AWA, Akai, Amazon, Android, Apex, BGH, Baird, Blitzwolf, Boulanger, Brandt, Bush, CCE, Cadillac, ContinentalEdison, Crown, DYON, Daewoo, Devant, Disney, Dynex, Elements, Emerson, Enseo, FPD, Fetch, GPX, Gigabyte, Grandin, Grundig, GuestTek, Hisense, Hitachi, Hotels, JVC, Kraft, LG, LodgeNet, Magnavox, Manta, Medion, Mivar, NEC, Onn, Panasonic, Philips, Pioneer, Planar, RCA, Samsung, Sanyo, Sceptre, Sharp, Silver, Soniq, Sony, Starwind, Strong, Symphonic, Syntax-Brillian, TCL, Telekom, Tevion, Toshiba, Vitec, Vizio, Zenith

## Integration notes (ESP32-C5)
- Part 1 decode: `timer_val`=carrier kHz, `times[]` in 10us, read `bitcompression` bits MSB-first per pair -> on/off index; build raw buffer, `IRsend::sendRaw(buf,len,timer_val)`. NA/EU pointer arrays must be generated from `code_naNNNCode`/`code_euNNNCode` (not in upstream file); Universal arrays provided.
- Part 2 parsed: IRremoteESP8266 protocol senders; raw: `sendRaw`.
- Sweep order suggestion: Universal + modern parsed/raw first (modern TVs), then NA (Asia/rest), then EU; ~200-250ms gap, cancellable, progress count on screen.
- Licence: Bruce AGPL-3.0 obligations apply to Part 1 if redistributed; Flipper-IRDB CC0; Mitch Altman original TV-B-Gone codes credited.
- Not hardware-tested. No code integrated into mark1/src/ yet.
