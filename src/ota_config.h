#pragma once
/* ============================================================
 * Mark 1.30 — GitHub OTA control (THE single place to set it)
 *
 * Nabin: when you upload this project to GitHub, set your repo
 * below (owner/name), then publish a GitHub Release:
 *   - Tag:      mark-1.0.0   (any tag containing the Mark number)
 *   - Asset:    Mortal-DIV-Mark1.0.0-NM-CYD-C5.app.bin
 *               (the .app.bin file, NOT .factory.bin)
 * The device (Tools -> Update Firmware -> GitHub OTA) checks
 *   https://api.github.com/repos/<repo>/releases/latest
 * compares the tag Mark number with the running firmware, and
 * downloads the .app.bin asset over HTTPS into the inactive
 * OTA partition. You control updates entirely from GitHub
 * Releases: publish = offer update, delete/draft = no update.
 * ============================================================ */
#ifndef GITHUB_OTA_REPO
#define GITHUB_OTA_REPO "muhammadnabin/Mortal-DIV" // Mark 1.34
#endif
/* Asset file name must contain this substring. */
#ifndef GITHUB_OTA_ASSET_MATCH
#define GITHUB_OTA_ASSET_MATCH ".app.bin"
#endif
