#!/usr/bin/env python3
"""Mortal DIV release checklist (run before publishing a release).

Usage:
    python3 scripts/release_check.py [--bins DIR]

Checks the source tree against version.json (the release manifest):
version/tag/asset-name consistency across README, CHANGELOG and the
firmware version string; OTA repo/asset rules; SD /firmware.bin
naming; TV-B-Gone counts; Switch 5 honest claim; board = 16 MB;
partition layout (app0/app1 OTA slots); stale partition files gone;
LICENSE/NOTICE present; .gitignore coverage; no legacy branding in
README/platformio.ini. With --bins DIR it also validates the built
factory/app images (presence, app-image magic, slot size limit) and
prints their SHA-256 digests for the release notes.

Manual steps this script cannot do (do them before publishing):
  [ ] Hardware-test factory flash at 0x0 on NM-CYD-C5 + NM-RF-HAT.
  [ ] Hardware-test GitHub OTA and SD update (/firmware.bin).
  [ ] Publish exactly ONE NM-CYD-C5 app asset
      (Mortal-DIV-Mark<version>-NM-CYD-C5.app.bin); only that exact
      board asset is selected, and its GitHub SHA-256 digest is
      REQUIRED (fail-closed) or the device refuses the OTA.
  [ ] Tag contains the Mark version, e.g. mark-1.0.0; release is not
      a draft/prerelease (device reads GitHub "latest").
  [ ] Attach LICENSE + NOTICE (or link the tagged source) and the
      SHA256SUMS from CI; read the NOTICE compatibility note.
Exit code 0 = all checks passed, 1 = failures listed.
"""
import argparse
import hashlib
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
fails = []


def check(cond, msg):
    print(("PASS " if cond else "FAIL ") + msg)
    if not cond:
        fails.append(msg)


def read(rel):
    p = ROOT / rel
    return p.read_text(errors="replace") if p.exists() else ""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bins", help="directory with built factory/app .bin files")
    args = ap.parse_args()

    manifest = json.loads(read("version.json") or "{}")
    ver = manifest.get("version", "")
    tag = manifest.get("tag", "")
    factory = manifest.get("assets", {}).get("factory", {}).get("file", "")
    app = manifest.get("assets", {}).get("app", {}).get("file", "")
    check(bool(ver and tag and factory and app), "version.json manifest complete")
    check(tag == f"mark-{ver}", f"tag {tag!r} matches version {ver!r}")
    check(factory == f"Mortal-DIV-Mark{ver}-NM-CYD-C5.factory.bin", "factory asset name exact")
    check(app == f"Mortal-DIV-Mark{ver}-NM-CYD-C5.app.bin", "app asset name exact (single .app.bin, NM-CYD-C5)")

    readme = read("README.md")
    for needle, msg in [
        (f"Mark {ver}", "README version"),
        (factory, "README factory asset"),
        (app, "README app asset"),
        ("firmware.bin", "README SD rename to /firmware.bin"),
        ("1,587", "README TV-B-Gone Full count 1,587"),
        ("407", "README TV-B-Gone Quick count 407"),
        ("1,630", "README TV-B-Gone database 1,630"),
        ("RF433 capture / replay (main menu)", "README Switch 5 RF433 claim"),
        ("app0", "README app-only slot caveat"),
        ("REQUIRED", "README OTA digest required"),
        ("fail-closed", "README OTA digest fail-closed"),
        ("exact NM-CYD-C5 app asset", "README exact OTA asset"),
        ("SD Backup", "README Settings SD Backup"),
        ("settings-export.json", "README SD Backup path"),
        ("System Monitor", "README System Monitor diagnostics"),
        ("last reset", "README System Monitor reset reason"),
        ("reset once", "README NVS reset-once note"),
        ("Built by Nabin", "README Built by Nabin"),
    ]:
        check(needle.lower() in readme.lower(), msg)
    # Legacy names split so this checker itself stays branding-clean.
    legacy = ["esp32" + "-div", "esp32" + "div", "cifer" + "tech"]
    check(not any(x in readme.lower() for x in legacy),
          "README has no legacy branding")
    check("AGPL-3.0-or-later" in readme, "README licence is AGPL, not plain MIT")

    check(f"Mark {ver}" in read("CHANGELOG.md"), "CHANGELOG entry for this Mark")
    check(ver in read("src/shared.h"), "firmware version string matches manifest")
    ota = read("src/ota_config.h")
    check("muhammadnabin/Mortal-DIV" in ota, "OTA repo is muhammadnabin/Mortal-DIV")
    check('"NM-CYD-C5"' in ota, "OTA asset match is exact NM-CYD-C5 board token")

    board = json.loads(read("boards/_jsonfiles/esp32c5.json") or "{}")
    check(board.get("upload", {}).get("flash_size") == "16MB", "board flash_size 16MB")
    check(board.get("upload", {}).get("maximum_size") == 16777216, "board maximum_size 16MB")

    parts = read("custom_16Mb.csv")
    check(re.search(r"app0,\s*app,\s*ota_0,\s*0x10000,\s*0x600000", parts) is not None,
          "partitions app0 0x10000/6MB")
    check(re.search(r"app1,\s*app,\s*ota_1,\s*0x610000,\s*0x600000", parts) is not None,
          "partitions app1 0x610000/6MB")
    check("custom_16Mb.csv" in read("platformio.ini"), "platformio.ini uses custom_16Mb.csv")
    for stale in ["custom_8Mb.csv", "partitions_16mb.csv"]:
        check(not (ROOT / stale).exists(), f"stale {stale} removed")

    lic = read("LICENSE")
    check("GNU AFFERO GENERAL PUBLIC LICENSE" in lic, "LICENSE contains AGPL-3.0 text")
    notice = read("NOTICE")
    check("Copyright (c) 2023" in notice, "NOTICE retains MIT copyright notice")
    check("GPL-2.0" in notice, "NOTICE flags GPL-2.0 compatibility note")

    gi = read(".gitignore")
    for pat in [".pio/", "*.bin", "*.elf", "*.map", "*.log", ".env"]:
        check(pat in gi, f".gitignore covers {pat}")

    pio = read("platformio.ini")
    check(not any(x in pio.lower() for x in legacy),
          "platformio.ini has no legacy branding")
    check("#652921bb12866b838c15278468e9eb88b72a4e7e" in pio,
          "IRremoteESP8266 pinned to commit, not moving branch")
    check("nm-cyd-c5-bisect" not in pio and "nm-cyd-c5-minimal" not in pio,
          "dead bisect/minimal envs removed")

    if args.bins:
        bdir = pathlib.Path(args.bins)
        max_app = manifest.get("assets", {}).get("app", {}).get("max_bytes", 0x600000)
        for name, is_app in [(factory, False), (app, True)]:
            p = bdir / name
            check(p.exists(), f"bin present: {name}")
            if not p.exists():
                continue
            data = p.read_bytes()
            print(f"  {name}: {len(data)} bytes sha256={hashlib.sha256(data).hexdigest()}")
            if is_app:
                check(100000 <= len(data) <= max_app, "app size within OTA slot")
                check(data[:1] == b"\xe9" and data[0x20:0x24] == bytes([0x32, 0x54, 0xCD, 0xAB]),
                      "app image magic + app-desc (not a factory image)")

    print(f"\n{'ALL CHECKS PASSED' if not fails else str(len(fails)) + ' CHECK(S) FAILED'}")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
