# Repo cleanup notes — Mortal DIV

Done in the Mark 1.0.0 repo pass:

- Removed stale partition files `custom_8Mb.csv` (8 MB single-factory
  layout) and `partitions_16mb.csv` (16 MB single-factory, no OTA
  slots). Only `custom_16Mb.csv` (app0/app1 OTA) remains.
- Removed dead PlatformIO debug environments `nm-cyd-c5-minimal` and
  `nm-cyd-c5-bisect-b/c/d/e` from `platformio.ini`.
- Removed PlatformIO `.piopm` metadata from vendored libs; `.gitignore`
  now covers `.pio/`, `*.bin`, `*.elf`, `*.map`, `*.log`, `.env*`,
  `.piopm`.
- Replaced the stale `tvbgone/README-tvbgone.md` ("not yet integrated",
  442 entries, files that no longer exist) with the integrated
  1,630 / Full 1,587 / Quick 407 truth.
- Pinned IRremoteESP8266 to a commit (was a moving branch).

Also done in the firmware rename pass:

- Main sketch renamed to `src/Mortal-DIV.ino`; user-visible strings
  and macros renamed to Mortal DIV / `MORTALDIV_*` throughout src.
  (Legacy upstream names remain only in LICENSE/NOTICE, where the
  licence notices require them.)

Left for a future pass:

- Delete `src/minimal_main.cpp`, `src/bisect_main.cpp`,
  `src/bisect_stubs.cpp`, then drop their `build_src_filter`
  exclusions in `platformio.ini` in the same change.
- Review `CORE_DEBUG_LEVEL=1` for release builds.

Not deleted (owner decision):

- Historical `.bin` builds and internal test/audit notes in the local
  working tree (not part of the repo; `*.bin` is gitignored).
- Vendored TFT_eSPI extras (Tools/, example fonts) — kept so the
  vendored library stays byte-identical to its release.
