#include <algorithm>
#include <vector>
#include "KeyboardUI.h"
#include "Touchscreen.h"
#include "config.h"
#include "icon.h"
#include "shared.h"
#include "sound.h"


namespace {
  static constexpr const char* SUBGHZ_DIR = "/subghz";
  static constexpr const char* SUBGHZ_EXPORT_PREFIX = "/subghz/profiles_";
  static constexpr const char* SUBGHZ_CURRENT_PATH = "/subghz/profiles_current.bin";
  static constexpr uint32_t SUBGHZ_EXPORT_MAGIC = 0x315A4753;

  struct __attribute__((packed)) SubGhzProfile {
    uint32_t frequency;
    uint32_t value;
    uint16_t bitLength;
    uint16_t protocol;
    char     name[16];
  };

  static constexpr uint16_t MAX_NAME_LENGTH = 16;
  static constexpr uint16_t PROFILE_SIZE = sizeof(SubGhzProfile);

  // Mark 1.33: pulse length packed into the protocol field (bits 0-3
  // protocol 1-12, bits 4-14 pulse us). Profile record stays 28 bytes,
  // so existing EEPROM/SD profiles keep loading (pulse 0 = protocol
  // default, exactly the old behaviour). EEPROM has no room to grow
  // the record: profiles end at byte 1440 = EEPROM_SIZE.
  static uint16_t subghzProfileProtocol(uint16_t packed) { return packed & 0x0F; }
  static uint16_t subghzProfilePulseUs(uint16_t packed) {
    const uint16_t pulse = (uint16_t)(packed >> 4);
    return (pulse >= 50 && pulse <= 2000) ? pulse : 0;
  }
  static uint16_t subghzPackProfileProtocol(uint16_t protocol, uint16_t pulseUs) {
    if (pulseUs < 50 || pulseUs > 2000) pulseUs = 0;
    return (uint16_t)((protocol & 0x0F) | (uint16_t)(pulseUs << 4));
  }

  static constexpr uint16_t ADDR_VALUE = 1280;
  static constexpr uint16_t ADDR_BITLEN = 1284;
  static constexpr uint16_t ADDR_PROTO = 1286;
  static constexpr uint16_t ADDR_FREQ = 1288;
  static constexpr uint16_t ADDR_PROFILE_COUNT = 1296;
  static constexpr uint16_t ADDR_PROFILE_START = 1300;
  static constexpr uint16_t MAX_PROFILES = 5;

  struct __attribute__((packed)) SubGhzExportHeader {
    uint32_t magic;
    uint16_t version;
    uint16_t count;
    uint16_t profileSize;
    uint16_t reserved;
  };

  static bool subghz_sd_mounted = false;
  static bool subghzMountSD() {
    if (subghz_sd_mounted) {
      if (SD.exists("/")) return true;
      subghz_sd_mounted = false;
    }

#if defined(CC1101_CS)
    pinMode(CC1101_CS, OUTPUT);
    digitalWrite(CC1101_CS, HIGH);
#endif

    restoreSdAfterSharedSpi();
    if (isSDCardAvailable()) {
      subghz_sd_mounted = true;
      return true;
    }
    return false;
  }

  static bool subghzEnsureDir(const char* dirPath) {
    if (!subghzMountSD()) return false;
    if (SD.exists(dirPath)) return true;
    if (SD.mkdir(dirPath)) return true;
    if (dirPath && dirPath[0] == '/') return SD.mkdir(dirPath + 1);
    return false;
  }

  static void clearProfilesInEeprom() {

    uint16_t zero = 0;
    EEPROM.put(ADDR_PROFILE_COUNT, zero);
    SubGhzProfile empty{};
    for (uint16_t i = 0; i < MAX_PROFILES; i++) {
      EEPROM.put(ADDR_PROFILE_START + (i * PROFILE_SIZE), empty);
    }
    EEPROM.commit();
  }

  static bool makeNextExportPath(String& outPath) {

    for (uint16_t i = 0; i < 10000; i++) {
      char buf[48];
      snprintf(buf, sizeof(buf), "%s%04u.bin", SUBGHZ_EXPORT_PREFIX, (unsigned)i);
      if (!SD.exists(buf)) { outPath = String(buf); return true; }
    }
    return false;
  }

  static bool findLatestExportPath(String& outPath) {

    for (int i = 9999; i >= 0; i--) {
      char buf[48];
      snprintf(buf, sizeof(buf), "%s%04u.bin", SUBGHZ_EXPORT_PREFIX, (unsigned)i);
      if (SD.exists(buf)) { outPath = String(buf); return true; }
    }
    return false;
  }

  static bool exportProfilesToSD(String& outPath, String* errOut = nullptr) {
    if (!subghzEnsureDir(SUBGHZ_DIR)) {
      if (errOut) *errOut = "SD not mounted";
      return false;
    }

    uint16_t count = 0;
    EEPROM.get(ADDR_PROFILE_COUNT, count);
    if (count > MAX_PROFILES) count = MAX_PROFILES;

    if (!makeNextExportPath(outPath)) {
      if (errOut) *errOut = "No free filename";
      return false;
    }

    File f = SD.open(outPath.c_str(), FILE_WRITE);
    if (!f) {
      if (errOut) *errOut = "Open failed";
      return false;
    }

    SubGhzExportHeader h{};
    h.magic = SUBGHZ_EXPORT_MAGIC;
    h.version = 1;
    h.count = count;
    h.profileSize = PROFILE_SIZE;
    h.reserved = 0;

    bool ok = (f.write((const uint8_t*)&h, sizeof(h)) == sizeof(h));
    for (uint16_t i = 0; ok && i < count; i++) {
      SubGhzProfile p{};
      int addr = ADDR_PROFILE_START + (i * PROFILE_SIZE);
      EEPROM.get(addr, p);
      ok = (f.write((const uint8_t*)&p, sizeof(p)) == sizeof(p));
    }
    f.close();

    if (!ok && errOut) *errOut = "Write failed";
    return ok;
  }

  static bool syncCurrentProfilesToSD(String* errOut = nullptr) {

    if (!subghzEnsureDir(SUBGHZ_DIR)) {
      if (errOut) *errOut = "SD not mounted";
      return false;
    }

    uint16_t count = 0;
    EEPROM.get(ADDR_PROFILE_COUNT, count);
    if (count > MAX_PROFILES) count = MAX_PROFILES;

    if (SD.exists(SUBGHZ_CURRENT_PATH)) SD.remove(SUBGHZ_CURRENT_PATH);
    File f = SD.open(SUBGHZ_CURRENT_PATH, FILE_WRITE);
    if (!f) {
      if (errOut) *errOut = "Open failed";
      return false;
    }

    SubGhzExportHeader h{};
    h.magic = SUBGHZ_EXPORT_MAGIC;
    h.version = 1;
    h.count = count;
    h.profileSize = PROFILE_SIZE;
    h.reserved = 0;

    bool ok = (f.write((const uint8_t*)&h, sizeof(h)) == sizeof(h));
    for (uint16_t i = 0; ok && i < count; i++) {
      SubGhzProfile p{};
      int addr = ADDR_PROFILE_START + (i * PROFILE_SIZE);
      EEPROM.get(addr, p);
      ok = (f.write((const uint8_t*)&p, sizeof(p)) == sizeof(p));
    }
    f.close();
    if (!ok && errOut) *errOut = "Write failed";
    return ok;
  }

  static bool importProfilesFromSD(const String& path, String* errOut = nullptr) {
    if (!subghzMountSD()) {
      if (errOut) *errOut = "SD not mounted";
      return false;
    }
    if (path.isEmpty() || !SD.exists(path.c_str())) {
      if (errOut) *errOut = "File not found";
      return false;
    }

    File f = SD.open(path.c_str(), FILE_READ);
    if (!f) {
      if (errOut) *errOut = "Open failed";
      return false;
    }

    SubGhzExportHeader h{};
    if (f.read((uint8_t*)&h, sizeof(h)) != sizeof(h)) { f.close(); if (errOut) *errOut="Bad header"; return false; }
    if (h.magic != SUBGHZ_EXPORT_MAGIC || h.version != 1) { f.close(); if (errOut) *errOut="Wrong file"; return false; }
    if (h.profileSize != PROFILE_SIZE) { f.close(); if (errOut) *errOut="Size mismatch"; return false; }

    uint16_t count = h.count;
    if (count > MAX_PROFILES) count = MAX_PROFILES;

    clearProfilesInEeprom();
    for (uint16_t i = 0; i < count; i++) {
      SubGhzProfile p{};
      if (f.read((uint8_t*)&p, sizeof(p)) != sizeof(p)) { f.close(); if (errOut) *errOut="Read failed"; return false; }
      p.name[MAX_NAME_LENGTH - 1] = '\0';
      EEPROM.put(ADDR_PROFILE_START + (i * PROFILE_SIZE), p);
    }
    EEPROM.put(ADDR_PROFILE_COUNT, count);
    EEPROM.commit();
    f.close();
    return true;
  }

  struct SubGhzFileEntry {
    String path;
    uint16_t count = 0;
    bool isCurrent = false;
  };

  static bool readExportHeader(File& f, SubGhzExportHeader& out, String* errOut = nullptr) {
    if (f.read((uint8_t*)&out, sizeof(out)) != sizeof(out)) { if (errOut) *errOut="Bad header"; return false; }
    if (out.magic != SUBGHZ_EXPORT_MAGIC || out.version != 1) { if (errOut) *errOut="Wrong file"; return false; }
    if (out.profileSize != PROFILE_SIZE) { if (errOut) *errOut="Size mismatch"; return false; }
    return true;
  }

  static bool readProfileAt(const String& path, uint16_t localIndex, SubGhzProfile& out, String* errOut = nullptr) {
    if (!subghzMountSD()) { if (errOut) *errOut="SD not mounted"; return false; }
    File f = SD.open(path.c_str(), FILE_READ);
    if (!f) { if (errOut) *errOut="Open failed"; return false; }
    SubGhzExportHeader h{};
    if (!readExportHeader(f, h, errOut)) { f.close(); return false; }
    uint16_t count = h.count; if (count > MAX_PROFILES) count = MAX_PROFILES;
    if (localIndex >= count) { f.close(); if (errOut) *errOut="Index OOR"; return false; }
    uint32_t off = (uint32_t)sizeof(SubGhzExportHeader) + (uint32_t)localIndex * (uint32_t)PROFILE_SIZE;
    if (!f.seek(off)) { f.close(); if (errOut) *errOut="Seek failed"; return false; }
    if (f.read((uint8_t*)&out, sizeof(out)) != sizeof(out)) { f.close(); if (errOut) *errOut="Read failed"; return false; }
    out.name[MAX_NAME_LENGTH - 1] = '\0';
    f.close();
    return true;
  }

  static bool listAllProfileFiles(std::vector<SubGhzFileEntry>& out, String* errOut = nullptr) {
    out.clear();
    if (!subghzMountSD()) { if (errOut) *errOut="SD not mounted"; return false; }
    if (!SD.exists(SUBGHZ_DIR)) { if (errOut) *errOut="No /subghz"; return false; }
    File d = SD.open(SUBGHZ_DIR);
    if (!d) { if (errOut) *errOut="Open dir failed"; return false; }

    for (;;) {
      File f = d.openNextFile();
      if (!f) break;
      if (f.isDirectory()) { f.close(); continue; }
      String name = String(f.name());
      { int sl = name.lastIndexOf('/'); if (sl >= 0) name = name.substring(sl + 1); } // Mark 1.25 basename
      String fullPath = String(SUBGHZ_DIR) + "/" + name;

      bool isCurrent = (name == "profiles_current.bin");
      bool isArchive = name.startsWith("profiles_") && name.endsWith(".bin") && !isCurrent;
      if (!isCurrent && !isArchive) { f.close(); continue; }

      SubGhzExportHeader h{};
      String herr;
      bool ok = readExportHeader(f, h, &herr);
      f.close();
      if (!ok) continue;

      uint16_t cnt = h.count;
      if (cnt > MAX_PROFILES) cnt = MAX_PROFILES;
      if (cnt == 0) continue;

      SubGhzFileEntry e;
      e.path = fullPath;
      e.count = cnt;
      e.isCurrent = isCurrent;
      out.push_back(e);
    }
    d.close();

    std::sort(out.begin(), out.end(), [](const SubGhzFileEntry& a, const SubGhzFileEntry& b) {
      if (a.isCurrent != b.isCurrent) return a.isCurrent > b.isCurrent;
      return a.path > b.path;
    });
    return true;
  }

  static uint16_t totalProfilesInIndex(const std::vector<SubGhzFileEntry>& files) {
    uint32_t total = 0;
    for (auto& f : files) total += f.count;
    if (total > 65535) total = 65535;
    return (uint16_t)total;
  }

  static bool locateGlobalIndex(const std::vector<SubGhzFileEntry>& files, uint16_t globalIndex,
                                String& outPath, uint16_t& outLocalIdx) {
    uint32_t idx = globalIndex;
    for (auto& fe : files) {
      if (idx < fe.count) {
        outPath = fe.path;
        outLocalIdx = (uint16_t)idx;
        return true;
      }
      idx -= fe.count;
    }
    return false;
  }

  static bool deleteProfileFromFile(const String& path, uint16_t localIndex, String* errOut = nullptr) {
    if (!subghzMountSD()) { if (errOut) *errOut="SD not mounted"; return false; }
    File f = SD.open(path.c_str(), FILE_READ);
    if (!f) { if (errOut) *errOut="Open failed"; return false; }
    SubGhzExportHeader h{};
    if (!readExportHeader(f, h, errOut)) { f.close(); return false; }
    uint16_t count = h.count; if (count > MAX_PROFILES) count = MAX_PROFILES;
    if (localIndex >= count) { f.close(); if (errOut) *errOut="Index OOR"; return false; }

    SubGhzProfile buf[MAX_PROFILES]{};
    for (uint16_t i = 0; i < count; i++) {
      if (f.read((uint8_t*)&buf[i], sizeof(SubGhzProfile)) != sizeof(SubGhzProfile)) { f.close(); if (errOut) *errOut="Read failed"; return false; }
      buf[i].name[MAX_NAME_LENGTH - 1] = '\0';
    }
    f.close();

    for (uint16_t i = localIndex; i + 1 < count; i++) buf[i] = buf[i + 1];
    count--;

    if (SD.exists(path.c_str())) SD.remove(path.c_str());
    File w = SD.open(path.c_str(), FILE_WRITE);
    if (!w) { if (errOut) *errOut="Open write failed"; return false; }

    SubGhzExportHeader nh{};
    nh.magic = SUBGHZ_EXPORT_MAGIC;
    nh.version = 1;
    nh.count = count;
    nh.profileSize = PROFILE_SIZE;
    nh.reserved = 0;
    bool ok = (w.write((const uint8_t*)&nh, sizeof(nh)) == sizeof(nh));
    for (uint16_t i = 0; ok && i < count; i++) {
      ok = (w.write((const uint8_t*)&buf[i], sizeof(SubGhzProfile)) == sizeof(SubGhzProfile));
    }
    w.close();
    if (!ok && errOut) *errOut="Write failed";

    if (ok && path.endsWith("profiles_current.bin")) {
      importProfilesFromSD(path, nullptr);
    }
    return ok;
  }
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

static constexpr int kSubghzScreenH = 320;

static int subghzContentBottom() {
  return featureHasTouchNavBar() ? touchNavContentBottomY() : kSubghzScreenH;
}

static void subghzClearBody(uint16_t color = TFT_BLACK) {
  if (featureHasTouchNavBar()) {
    featureClearContent(color);
  } else {
    tft.fillScreen(color);
  }
}

static constexpr unsigned long kSubghzNavDebounceMs = 200;

static void subghzWaitNavRelease(int pin) {
  const uint32_t t0 = millis();
  while (isTouchNavButtonPressed(pin) && millis() - t0 < 700) { // Mark 1.23 bounded
    delay(10);
  }
  delay(kSubghzNavDebounceMs);
}

static void subghzRedrawNavChrome() {
  if (!featureHasTouchNavBar()) {
    return;
  }
  invalidateTouchButtonCue();
  redrawTouchButtonBar();
  maintainTouchNavBar();
}

static bool subghzWaitWithNav(uint32_t ms) {
  const uint32_t until = millis() + ms;
  while ((int32_t)(millis() - until) < 0) {
    if (feature_exit_requested || featureExitButtonPressed()) {
      return false;
    }
    if (featureHasTouchNavBar()) {
      maintainTouchNavBar();
    }
    delay(50);
  }
  return true;
}

static void subghzSetReplayNavLabels() {
  setTouchNavLabels("Freq-", "Scan", "Exit", "Send", "Freq+"); // Mark 1.29: Scan was hidden tiny icon; Save = floppy icon
}

static void subghzSetJammerNavLabels() {
  setTouchNavLabels("Freq-", "Grab", "Exit", "Toggle", "Freq+");
}

static void subghzSetProfileNavLabels() {
  setTouchNavLabels("Delete", "Next", "Exit", "Prev", "TX");
}

static void subghzSetBruteNavLabels() {
  setTouchNavLabels("Prev", "Sel", "Exit", "Go", "Next");
}

/* CC1101 MARCSTATE (status reg 0x35, needs burst-read via
 * SpiReadStatus; the old SpiReadReg single-read returned garbage
 * and its result was ignored, so "Done!" showed even when the
 * radio never entered TX -- wrong HAT switch / module absent).
 * TX state is 0x13. Poll bounded: calibration/FSTXON transients
 * settle in a few ms; 50 ms without TX means no transmission. */
static uint8_t cc1101MarcState() {
  return ELECHOUSE_cc1101.SpiReadStatus(CC1101_MARCSTATE) & 0x1F;
}
static bool cc1101WaitTx(uint8_t* lastState) {
  const uint32_t t0 = millis();
  uint8_t st = cc1101MarcState();
  while (st != 0x13 && millis() - t0 < 50) {
    delay(1);
    st = cc1101MarcState();
  }
  if (lastState) *lastState = st;
  return st == 0x13;
}

namespace replayat { void replayHandleNavButtons(); }
namespace subjammer { void subjammerHandleNavButtons(); }
namespace SavedProfile { void profileHandleNavButtons(); }
namespace SubBrute { void bruteHandleNavButtons(); }

namespace replayat {

#define EEPROM_SIZE 1440

#define ADDR_VALUE         1280
#define ADDR_BITLEN        1284
#define ADDR_PROTO         1286
#define ADDR_FREQ          1288
#define ADDR_PROFILE_COUNT 1296
#define ADDR_PROFILE_START 1300
#define MAX_PROFILES       5

#define SCREEN_WIDTH  240
#define SCREENHEIGHT 320
#define SCREEN_HEIGHT 320

static bool uiDrawn = false;

void runUI();
void sendSignal();
void saveProfile();
void updateDisplay();

#define MAX_NAME_LENGTH 16

const char* randomNames[] = {
  "Signal", "Remote", "KeyFob", "GateOpener", "DoorLock",
  "RFTest", "Profile", "Control", "Switch", "Beacon"
};
const uint8_t numRandomNames = 10;

struct __attribute__((packed)) Profile {
    uint32_t frequency;
    uint32_t value;
    uint16_t bitLength;
    uint16_t protocol;
    char name[MAX_NAME_LENGTH];
};

#define PROFILE_SIZE sizeof(Profile)

uint16_t profileCount = 0;

RCSwitch mySwitch = RCSwitch();
// Mark 1.34: float FFT (was double). The C5 FPU is single-precision,
// so double FFT ran in soft-float and ate most of the frame budget;
// float halves spectrum cost with no visible change.
ArduinoFFT<float> FFTSUB;

const uint16_t samplesSUB = 128; // Replay FFT is 128-pt; arrays shrunk to match (was 256)
const float FrequencySUB = 5000.0f;

float attenuation_num = 10.0f;

unsigned int sampling_period;
unsigned long micro_s;

float vRealSUB[samplesSUB];
float vImagSUB[samplesSUB];

// Mark 1.34: per-frequency spectrum colours (Nabin's approved Replay
// look): each of the 64 FFT bins owns a hue (cyan -> green -> yellow
// -> orange -> red across the band), brightness = magnitude. LUT is
// [bin][brightness step], built once in ReplayAttackSetup. The old
// magnitude-only heat palette (red/green/blue) is gone.
static constexpr uint8_t kSpecBins = 64;
static constexpr uint8_t kSpecLevels = 32;
static uint16_t s_specLut[kSpecBins][kSpecLevels];
static bool s_specLutReady = false;

static void replayBuildSpectrumLut() {
  if (s_specLutReady) return;
  for (int j = 0; j < kSpecBins; j++) {
    // Hue ramp in RGB888: 0=cyan, 21=green, 36=yellow, 52=orange, 63=red.
    float r, g, b;
    const float t = (float)j / (float)(kSpecBins - 1); // 0..1
    if (t < 0.33f)      { r = 0.0f;            g = 0.55f + 1.36f * t; b = 1.0f - 3.0f * t; }
    else if (t < 0.58f) { r = (t - 0.33f) * 4.0f; g = 1.0f;             b = 0.0f; }
    else                { r = 1.0f;            g = 1.0f - (t - 0.58f) * 2.1f; b = 0.0f; }
    if (g > 1.0f) g = 1.0f;
    if (g < 0.08f) g = 0.08f;
    if (b < 0.0f) b = 0.0f;
    for (int lvl = 0; lvl < kSpecLevels; lvl++) {
      // Brightness floor 0.14: idle waterfall stays faintly visible
      // (never a black void), loud bins go full neon.
      const float s = 0.14f + 0.86f * (float)lvl / (float)(kSpecLevels - 1);
      const uint16_t r5 = (uint16_t)(r * s * 31.0f + 0.5f);
      const uint16_t g6 = (uint16_t)(g * s * 63.0f + 0.5f);
      const uint16_t b5 = (uint16_t)(b * s * 31.0f + 0.5f);
      s_specLut[j][lvl] = (uint16_t)((r5 << 11) | (g6 << 5) | b5);
    }
  }
  s_specLutReady = true;
}

unsigned int epochSUB = 0;
unsigned int colorcursor = 2016;

int rssi;

static constexpr uint8_t REPLAY_RX_PIN = SUBGHZ_RX_PIN;
static constexpr uint8_t REPLAY_TX_PIN = SUBGHZ_TX_PIN;

/** RCSwitch::disableReceive() errors if no ISR was ever attached — track arm state. */
static bool s_replayRxArmed = false;

static void replayArmReceive() {
  pinMode(REPLAY_RX_PIN, INPUT);
  pinMode(REPLAY_TX_PIN, INPUT);
  mySwitch.enableReceive(REPLAY_RX_PIN);
  mySwitch.resetAvailable();
  s_replayRxArmed = true;
}

static void replayDisarmReceive() {
  if (!s_replayRxArmed) {
    return;
  }
  mySwitch.disableReceive();
  s_replayRxArmed = false;
}

uint32_t receivedValue = 0;
uint16_t receivedBitLength = 0;
uint16_t receivedProtocol = 0;
// Mark 1.24: validated capture (freq+pulse at decode time) + send state
static uint16_t s_captureFreqIdx = 0;
static uint16_t s_capturePulseUs = 0;
static bool s_captureValid = false;
static bool s_sending = false;
static uint8_t s_sendRepeat = 0;
static uint8_t s_captureHits = 0;      // consistent decodes seen
static uint32_t s_captureLockUntilMs = 0;
static constexpr uint8_t kSendRepeats = 8;
#define ADDR_CAPTURE_MAGIC 1290
#define ADDR_CAPTURE_PULSE 1292
#define ADDR_CAPTURE_FREQ  1294
#define CAPTURE_MAGIC 0xD124
const int rssi_threshold = -75;

static const uint32_t subghz_frequency_list[] = {
    300000000, 303875000, 304250000, 310000000, 314000000, 315000000,
    318000000, 390000000, 418000000, 433075000, 433420000, 433920000,
    434420000, 434775000, 438900000, 868350000, 915000000, 925000000
};

uint16_t currentFrequencyIndex = 0;
int yshift = 20;

// Mark 1.33: EEPROM commit debounce. Freq step / RSSI lock only stage
// the value; one commit lands after 1.5s quiet (or on Exit), so
// scrolling no longer stalls on a flash write per step.
static bool s_freqPersistPending = false;
static uint32_t s_freqPersistDueMs = 0;
static void replayScheduleFreqPersist() {
  EEPROM.put(ADDR_FREQ, currentFrequencyIndex); // RAM staging only
  s_freqPersistPending = true;
  s_freqPersistDueMs = millis() + 1500;
}
static void replayFlushFreqPersist(bool force = false) {
  if (s_freqPersistPending &&
      (force || (int32_t)(millis() - s_freqPersistDueMs) >= 0)) {
    // Only clear pending when the commit actually landed; a
    // failed commit retries on the next flush instead of
    // silently losing the staged frequency.
    if (EEPROM.commit()) {
      s_freqPersistPending = false;
    } else if (!force) {
      s_freqPersistDueMs = millis() + 1500;
    }
  }
}

static bool autoScanEnabled = false;
static uint16_t scanIndex = 0;
// Mark 1.29: common remotes first. Before, entry was MANUAL at persisted
// freq (default 300.00) with scan toggle only on a tiny top icon, so a
// 434.42 remote never captured and Send said "no capture".
static const uint8_t kScanOrder[] = {12,11,10,9,13,14,5,7,15,16,8,17,3,4,6,0,1,2};
static uint8_t s_scanPos = 0;
static uint32_t lastHopMs = 0;
static uint32_t lockUntilMs = 0;
static constexpr uint32_t SCAN_DWELL_MS = 220;
static constexpr uint32_t SCAN_DWELL_LOW_MS = 360;
static constexpr uint32_t SCAN_SETTLE_MS = 70;
static constexpr uint32_t SCAN_SETTLE_LOW_MS = 95;
static constexpr uint32_t SCAN_SETTLE_BAND_MS = 140;
static constexpr uint32_t LOCK_HOLD_MS  = 2500;
static constexpr uint32_t RSSI_LOCK_MS  = 2500; // Mark 1.29 hold for decode
static constexpr int      RSSI_DETECT_THRESHOLD = -65; // Mark 1.29 was -58: lock rarely fired
static constexpr int      RSSI_DETECT_THRESHOLD_LOW = -70;
static constexpr int      RSSI_CLEAR_THRESHOLD  = -66;
static constexpr int      RSSI_CLEAR_THRESHOLD_LOW = -76;
static constexpr int      RSSI_DECODE_THRESHOLD = -55;
static constexpr int      RSSI_DECODE_THRESHOLD_LOW = -66;
static constexpr uint32_t RSSI_SAMPLE_MS = 45;
static constexpr uint8_t  RSSI_DETECT_HITS = 2; // Mark 1.29
static constexpr uint8_t  RSSI_DETECT_HITS_LOW = 2;
static constexpr uint32_t DECODE_MIN_DWELL_MS = 130;
static constexpr uint32_t DECODE_MIN_DWELL_LOW_MS = 180;
static constexpr uint32_t UI_SCAN_UPDATE_MS = 250;
static uint32_t lastUiScanUpdateMs = 0;
static uint32_t scanSettledAtMs = 0;
static uint32_t lastRssiSampleMs = 0;
static uint8_t  rssiDetectStreak = 0;
static bool     rssiHot = false;

static uint32_t lastDetectAlertMs = 0;
static uint16_t lastDetectAlertFreq = 0xFFFF;
static uint32_t notifHideAtMs = 0;
static bool notifActive = false;

/* Mark 1.26: no private LEDC owner here; detect cue goes through
 * the sound task (guaranteed stop, capped duty). */
static void replayBeep() { soundPlay(SoundFx::Detect); }
static void replayBeepPoll() {} // task owns stopping now

static void replayShowDetectNotice(const String& reason, int rssi = 0) {
  uint32_t now = millis();

  if (now - lastDetectAlertMs < 1200 && lastDetectAlertFreq == currentFrequencyIndex) return;
  lastDetectAlertMs = now;
  lastDetectAlertFreq = currentFrequencyIndex;

  char msg[96];
  float mhz = subghz_frequency_list[currentFrequencyIndex] / 1000000.0f;

  snprintf(msg, sizeof(msg), "%s @ %.2f MHz | RSSI %d", reason.c_str(), mhz, rssi);
  Serial.printf("[replay] %s\n", msg);
  // Mark 1.29: NO popup here. The old notification made ReplayAttackLoop
  // return before the decode check for 1.5s, discarding the very burst
  // that triggered it. Banner (updateDisplay) + beep only.
  replayBeep();
}

static inline uint16_t freqCount() {
  return (uint16_t)(sizeof(subghz_frequency_list) / sizeof(subghz_frequency_list[0]));
}

static bool replayFreqIsLowBand(uint16_t idx) {
  return subghz_frequency_list[idx % freqCount()] < 350000000UL;
}

static uint8_t replayFreqBandId(uint16_t idx) {
  const uint32_t hz = subghz_frequency_list[idx % freqCount()];
  if (hz < 350000000UL) {
    return 0;
  }
  if (hz < 500000000UL) {
    return 1;
  }
  return 2;
}

static bool replayFreqBandChanged(uint16_t prevIdx, uint16_t newIdx) {
  return replayFreqBandId(prevIdx) != replayFreqBandId(newIdx);
}

static int replayRssiDetectThreshold() {
  return replayFreqIsLowBand(currentFrequencyIndex) ? RSSI_DETECT_THRESHOLD_LOW
                                                    : RSSI_DETECT_THRESHOLD;
}

static int replayRssiClearThreshold() {
  return replayFreqIsLowBand(currentFrequencyIndex) ? RSSI_CLEAR_THRESHOLD_LOW
                                                    : RSSI_CLEAR_THRESHOLD;
}

static int replayRssiDecodeThreshold() {
  return replayFreqIsLowBand(currentFrequencyIndex) ? RSSI_DECODE_THRESHOLD_LOW
                                                    : RSSI_DECODE_THRESHOLD;
}

static uint32_t replayScanDwellMs() {
  // Mark 1.29: RCSwitch needs 2 sync gaps; 220ms straddled bursts.
  if (currentFrequencyIndex >= 9 && currentFrequencyIndex <= 14) return 550; // 433/434 common
  return replayFreqIsLowBand(currentFrequencyIndex) ? SCAN_DWELL_LOW_MS : SCAN_DWELL_MS;
}

static uint32_t replayDecodeMinDwellMs() {
  return replayFreqIsLowBand(currentFrequencyIndex) ? DECODE_MIN_DWELL_LOW_MS
                                                    : DECODE_MIN_DWELL_MS;
}

static void tuneToIndex(uint16_t idx, bool persist = true) {
  currentFrequencyIndex = idx % freqCount();
  ELECHOUSE_cc1101.setSidle();
  ELECHOUSE_cc1101.setMHZ(subghz_frequency_list[currentFrequencyIndex] / 1000000.0);
  ELECHOUSE_cc1101.SetRx();
  if (persist) {
    replayScheduleFreqPersist(); // Mark 1.33 debounced commit
  }
}

static void replayClearScanLock() {
  lockUntilMs = 0;
  rssiHot = false;
  rssiDetectStreak = 0;
}

static bool replayLooksLikeRealDecode(uint32_t value, uint16_t bits, uint16_t proto) {
  if (value == 0) {
    return false;
  }
  if (bits < 8 || bits > 32) { // Mark 1.24 uint32 value
    return false;
  }
  if (proto < 1 || proto > 12) {
    return false;
  }
  return true;
}

static void replayScanHopTo(uint16_t idx, uint16_t fromIdx) {
  tuneToIndex(idx, false);
  mySwitch.resetAvailable();
  mySwitch.setReceiveTolerance(replayFreqIsLowBand(idx) ? 50 : 40);

  uint32_t settleMs = SCAN_SETTLE_MS;
  if (replayFreqBandChanged(fromIdx, idx)) {
    settleMs = SCAN_SETTLE_BAND_MS;
  } else if (replayFreqIsLowBand(idx)) {
    settleMs = SCAN_SETTLE_LOW_MS;
  }
  scanSettledAtMs = millis() + settleMs;
  rssiDetectStreak = 0;
  lastRssiSampleMs = 0;
}

static void replayBeginAutoScan() {
  s_scanPos = 0;
  for (uint8_t i = 0; i < sizeof(kScanOrder); i++)
    if (kScanOrder[i] == currentFrequencyIndex) { s_scanPos = i; break; }
  scanIndex = currentFrequencyIndex;
  lastHopMs = 0;
  scanSettledAtMs = 0;
  lastRssiSampleMs = 0;
  replayClearScanLock();
  lastUiScanUpdateMs = 0;
  mySwitch.resetAvailable();
}

static bool replayAutoScanReadyForDecode(uint32_t now) {
  if (lastHopMs == 0 || (now - lastHopMs) < replayDecodeMinDwellMs()) {
    return false;
  }
  if (now < scanSettledAtMs) {
    return false;
  }
  return ELECHOUSE_cc1101.getRssi() > replayRssiDecodeThreshold();
}

static void replaySampleRssiForScan(uint32_t now) {
  if (now < scanSettledAtMs) {
    return;
  }
  if (lastRssiSampleMs != 0 && (now - lastRssiSampleMs) < RSSI_SAMPLE_MS) {
    return;
  }

  const int rssi = ELECHOUSE_cc1101.getRssi();
  const int detectThreshold = replayRssiDetectThreshold();
  const uint8_t detectHits = replayFreqIsLowBand(currentFrequencyIndex) ? RSSI_DETECT_HITS_LOW
                                                                        : RSSI_DETECT_HITS;
  if (rssi > detectThreshold) {
    if (rssiDetectStreak < 255) {
      rssiDetectStreak++;
    }
    if (!rssiHot && rssiDetectStreak >= detectHits) {
      rssiHot = true;
      lockUntilMs = now + RSSI_LOCK_MS;
      replayScheduleFreqPersist(); // Mark 1.33 debounced commit
      replayShowDetectNotice("RSSI", rssi);
    }
  } else {
    rssiDetectStreak = 0;
    if (rssiHot && rssi < replayRssiClearThreshold()) {
      rssiHot = false;
    }
  }
  lastRssiSampleMs = now;
}

static void replayFreqNext() {
  soundPlay(SoundFx::Move); // Mark 1.33 click
  autoScanEnabled = false;
  replayClearScanLock();
  tuneToIndex((uint16_t)((currentFrequencyIndex + 1) % freqCount()), true);
  updateDisplay();
}

static void replayFreqPrev() {
  soundPlay(SoundFx::Move); // Mark 1.33 click
  autoScanEnabled = false;
  replayClearScanLock();
  tuneToIndex((uint16_t)((currentFrequencyIndex + freqCount() - 1) % freqCount()), true);
  updateDisplay();
}

static void replayInvalidateDisplay(); // Mark 1.29 fwd
static void replayToggleAuto() {
  autoScanEnabled = !autoScanEnabled;
  if (autoScanEnabled) {
    replayBeginAutoScan();
    soundPlay(SoundFx::ScanStart); // Mark 1.29
  } else {
    replayClearScanLock();
    soundPlay(SoundFx::ToggleOff);
  }
  replayInvalidateDisplay();
  updateDisplay();
}

static void replayTrySave() {
  if (!s_captureValid || receivedValue == 0) { // Mark 1.25
    return;
  }
  autoScanEnabled = false;
  replayClearScanLock();
  saveProfile();
}

static bool s_replayStaticDrawn = false;

struct ReplayDisplayCache {
  uint16_t freqIndex = 0xFFFF;
  uint8_t modeState = 0xFF;
  uint16_t bitLength = 0xFFFF;
  int16_t rssi = -9999;
  uint16_t protocol = 0xFFFF;
  uint32_t value = 0xFFFFFFFF;
  bool valid = false;
};

static ReplayDisplayCache s_replayDisp;

static void replayInvalidateDisplay() {
  s_replayStaticDrawn = false;
  s_replayDisp = ReplayDisplayCache{};
}

static void replayRestoreStatusPanel() {
  replayInvalidateDisplay();
  updateDisplay();
}

static uint8_t replayModeState() {
  const bool locked = (autoScanEnabled && lockUntilMs != 0 &&
                       (int32_t)(millis() - lockUntilMs) < 0);
  if (locked) {
    return 2;
  }
  return autoScanEnabled ? 1 : 0;
}

static constexpr int kReplayStatusLineY = 80;
static constexpr int kReplayValueLineH = 11;
// Mark 1.34: bigger RSSI bar in the default Matrix green directly
// under the status separator; spectrum waterfall starts below it.
static constexpr int kReplayBarY = 82;
static constexpr int kReplayBarH = 6;
static constexpr int kReplayGraphY = kReplayBarY + kReplayBarH + 2; // 90

static void replayDrawRssiBar(int rssiDbm) {
  const int x = 4, w = 232;
  tft.drawRect(x, kReplayBarY, w, kReplayBarH, UI_LINE);
  const int innerW = w - 2;
  int fill = (rssiDbm + 100) * innerW / 65; // -100..-35 dBm
  if (fill < 0) fill = 0;
  if (fill > innerW) fill = innerW;
  if (fill > 0) tft.fillRect(x + 1, kReplayBarY + 1, fill, kReplayBarH - 2, GREEN);
  if (fill < innerW) {
    tft.fillRect(x + 1 + fill, kReplayBarY + 1, innerW - fill, kReplayBarH - 2, 0x0120);
  }
}

static void replayDrawStatusSeparator() {
  tft.drawFastHLine(0, kReplayStatusLineY, 240, UI_LINE);
}

static void replayDrawValueCell(int x, int y, int w, int h, const String& text, uint16_t color) {
  const int maxH = kReplayStatusLineY - y;
  if (maxH <= 0) {
    return;
  }
  const int clipH = min(h, maxH);
  tft.fillRect(x, y, w, clipH, TFT_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(color, FEATURE_BG);
  tft.setCursor(x, y);
  tft.print(text);
}

static void replayDrawStaticChrome() {
  if (s_replayStaticDrawn) {
    return;
  }

  const int bodyBottom = subghzContentBottom();
  const int infoH = min(kReplayStatusLineY - 36, bodyBottom - 36);
  if (infoH > 0) {
    tft.fillRect(0, 36, 240, infoH, TFT_BLACK); // Mark 1.24 clear full info band
  }
  tft.drawFastHLine(0, 35, 240, UI_LINE); // Mark 1.31 border above freq (was clipping)
  replayDrawStatusSeparator();

  tft.setTextSize(1);
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  // Mark 1.24 non-overlapping rows: freq+mode / Bit+Ptc+RSSI / Val
  tft.setTextFont(1); // Mark 1.31 upstream info rows y40/55/70 size1
  tft.setCursor(5, 40); tft.print("Freq:");
  tft.setCursor(5, 55); tft.print("Bit:");
  tft.setCursor(80, 55); tft.print("Ptc:");
  tft.setCursor(150, 55); tft.print("RSSI:");
  tft.setCursor(5, 70); tft.print("Val:");

  s_replayStaticDrawn = true;
}

void replayHandleNavButtons() {
  if (!featureHasTouchNavBar()) {
    return;
  }

  if (isTouchNavButtonPressedEdge(BTN_LEFT)) {
    replayFreqPrev();
    subghzWaitNavRelease(BTN_LEFT);
  }
  if (isTouchNavButtonPressedEdge(BTN_RIGHT)) {
    replayFreqNext();
    subghzWaitNavRelease(BTN_RIGHT);
  }
  if (isTouchNavButtonPressedEdge(BTN_UP)) {
    autoScanEnabled = false;
    replayClearScanLock();
    sendSignal(); // Mark 1.24 validates + No-capture feedback
    subghzWaitNavRelease(BTN_UP);
  }
  if (isTouchNavButtonPressedEdge(BTN_DOWN)) {
    replayToggleAuto(); // Mark 1.29 Scan button (Save = floppy icon)
    subghzWaitNavRelease(BTN_DOWN);
  }
}

void updateDisplay() {
    replayDrawStaticChrome();

    const uint8_t modeState = replayModeState();
    const int16_t rssi = ELECHOUSE_cc1101.getRssi();
    char freqBuf[16];
    char modeBuf[8];
    char bitBuf[8];
    char rssiBuf[8];
    char ptcBuf[8];
    char valBuf[16];

    snprintf(freqBuf, sizeof(freqBuf), "%.2f MHz",
             subghz_frequency_list[currentFrequencyIndex] / 1000000.0);
    if (modeState == 2) {
      snprintf(modeBuf, sizeof(modeBuf), "LOCK");
    } else {
      snprintf(modeBuf, sizeof(modeBuf), "%s", modeState == 1 ? "AUTO" : "MAN ");
    }
    snprintf(bitBuf, sizeof(bitBuf), "%d", receivedBitLength);
    snprintf(rssiBuf, sizeof(rssiBuf), "%d", rssi);
    snprintf(ptcBuf, sizeof(ptcBuf), "%d", receivedProtocol);
    snprintf(valBuf, sizeof(valBuf), "%lu", (unsigned long)receivedValue);

    const bool fullRedraw = !s_replayDisp.valid;
    tft.setTextFont(1); tft.setTextSize(1); // Mark 1.31 upstream size1 rows
    if (fullRedraw || s_replayDisp.freqIndex != currentFrequencyIndex) {
      replayDrawValueCell(44, 40, 120, kReplayValueLineH, freqBuf, GREEN);
      s_replayDisp.freqIndex = currentFrequencyIndex;
    }
    if (fullRedraw || s_replayDisp.modeState != modeState) {
      replayDrawValueCell(190, 40, 46, kReplayValueLineH, modeBuf, GREEN);
      s_replayDisp.modeState = modeState;
    }
    if (fullRedraw || s_replayDisp.bitLength != receivedBitLength) {
      replayDrawValueCell(35, 55, 40, kReplayValueLineH, bitBuf, GREEN);
      s_replayDisp.bitLength = receivedBitLength;
    }
    if (fullRedraw || s_replayDisp.rssi != rssi) {
      replayDrawValueCell(185, 55, 50, kReplayValueLineH, rssiBuf, GREEN);
      replayDrawRssiBar(rssi); // Mark 1.34 bigger default-colour bar
      s_replayDisp.rssi = rssi;
    }
    if (fullRedraw || s_replayDisp.protocol != receivedProtocol) {
      replayDrawValueCell(110, 55, 36, kReplayValueLineH, ptcBuf, GREEN);
      s_replayDisp.protocol = receivedProtocol;
    }
    if (fullRedraw || s_replayDisp.value != receivedValue) {
      replayDrawValueCell(35, 70, 66, kReplayValueLineH, valBuf, GREEN);
      s_replayDisp.value = receivedValue;
    }

    replayDrawStatusSeparator();
    // Mark 1.31: compact status on the Val row (upstream graph starts
    // y=81; the 1.29 banner+RSSI bar ate 28 graph rows). Big Scan /
    // Send stay on the touch nav bar; CAPTURED/SCANNING stays visible.
    {
      const bool captured = s_captureValid && receivedValue != 0;
      const char* banner = captured ? "CAPTURED! TAP SEND"
                         : (autoScanEnabled && rssiHot) ? "SIGNAL! HOLD BTN"
                         : autoScanEnabled ? "SCANNING: HOLD BTN"
                                           : "TAP SCAN + HOLD";
      static const char* s_lastBanner = nullptr;
      if (fullRedraw || banner != s_lastBanner) {
        tft.fillRect(104, 70, 136, 11, TFT_BLACK);
        tft.setTextFont(1); tft.setTextSize(1); tft.setTextColor(GREEN, FEATURE_BG);
        tft.setCursor(104, 70); tft.print(banner);
        s_lastBanner = banner;
      }
    }

    s_replayDisp.valid = true;
    /* Do NOT idle/retune here — that drops RCSwitch pulse timing mid-receive. */
}

String getUserInputName() {
  OnScreenKeyboardConfig cfg;
  cfg.titleLine1     = "[!] Set a name for the saved profile.";
  cfg.titleLine2     = "(max 15 chars, ^ caps, # sym)";
  osKeyboardUseStandardLayout(cfg);
  cfg.maxLen         = MAX_NAME_LENGTH - 1;
  cfg.shuffleNames   = randomNames;
  cfg.shuffleCount   = numRandomNames;
  cfg.buttonsY       = 195;
  cfg.backLabel      = "Back";
  cfg.middleLabel    = "Shuffle";
  cfg.okLabel        = "OK";
  cfg.enableShuffle  = true;
  cfg.requireNonEmpty = true;
  cfg.emptyErrorMsg  = "Name cannot be empty!";

  OnScreenKeyboardResult r = showOnScreenKeyboard(cfg, "");

  if (!r.accepted) {

    subghzClearBody(TFT_BLACK);
    uiDrawn = false;
    replayRestoreStatusPanel();
    runUI();
    subghzRedrawNavChrome();
  }
  return r.text;
}

static void replayFinishSend(bool done) {
  mySwitch.disableTransmit();
  pinMode(REPLAY_TX_PIN, INPUT);
  pinMode(REPLAY_RX_PIN, INPUT);
  ELECHOUSE_cc1101.setSidle();
  ELECHOUSE_cc1101.setMHZ(subghz_frequency_list[currentFrequencyIndex] / 1000000.0);
  ELECHOUSE_cc1101.SetRx();
  s_sending = false;
  replayArmReceive();
  tft.fillRect(0, 36, 240, kReplayStatusLineY - 36, TFT_BLACK);
  tft.setTextFont(1); tft.setTextSize(1); tft.setTextColor(UI_ICON, FEATURE_BG);
  tft.setCursor(10, 44); tft.print(done ? "Done!" : "TX FAILED - check Switch 4");
  soundPlay(done ? SoundFx::Success : SoundFx::Error);
  uiDrawn = false;
  replayRestoreStatusPanel();
}
void sendSignal() {
  if (s_sending) return;
  if (!s_captureValid || !replayLooksLikeRealDecode(receivedValue, receivedBitLength, receivedProtocol)) {
    tft.fillRect(0, 36, 240, kReplayStatusLineY - 36, TFT_BLACK);
    tft.setTextFont(1); tft.setTextSize(1); tft.setTextColor(UI_WARN, FEATURE_BG);
    tft.setCursor(10, 44); tft.print("No capture yet - scanning now:");
    tft.setCursor(10, 58); tft.print("hold remote button 3-5 sec");
    soundPlay(SoundFx::Error);
    autoScanEnabled = true; replayBeginAutoScan();
    uiDrawn = false; replayInvalidateDisplay();
    return;
  }
  /* Upstream-style continuous send. The old one-repeat-per-loop
   * poll interleaved TFT draws, yield() and touch polling (shared
   * SPI, finger still on the Send button) between repeats, which
   * broke the pulse train on hardware. Now: wait for touch lift
   * BEFORE arming the radio, do every draw first, then disarm ->
   * config -> SetTx -> one send with repeat 8, with no TFT /
   * touch / SPI / yield in between. ~8 frames of 24-bit proto-1
   * is well under a second; Exit is honoured right after. */
  waitTouchLift();
  soundPlay(SoundFx::Send);
  autoScanEnabled = false; replayClearScanLock();
  tft.fillRect(0, 36, 240, kReplayStatusLineY - 36, TFT_BLACK);
  tft.setTextFont(1); tft.setTextSize(1); tft.setTextColor(UI_ICON, FEATURE_BG);
  tft.setCursor(10, 44);
  tft.printf("Sending %.2f MHz", subghz_frequency_list[s_captureFreqIdx] / 1000000.0);
  tft.setCursor(10, 58); tft.print(receivedValue);
  tft.print("  x8");
#if defined(SD_CS)
  pinMode(SD_CS, OUTPUT); digitalWrite(SD_CS, HIGH);
#endif
  pinMode(CC1101_CS, OUTPUT); digitalWrite(CC1101_CS, HIGH);
  replayDisarmReceive();
  ELECHOUSE_cc1101.setSidle();
  ELECHOUSE_cc1101.setMHZ(subghz_frequency_list[s_captureFreqIdx] / 1000000.0);
  ELECHOUSE_cc1101.setCCMode(0);
  ELECHOUSE_cc1101.setModulation(2); // ASK/OOK
  ELECHOUSE_cc1101.setPA(12);
  pinMode(REPLAY_TX_PIN, OUTPUT); digitalWrite(REPLAY_TX_PIN, LOW);
  mySwitch.enableTransmit(REPLAY_TX_PIN);
  if (s_capturePulseUs >= 50 && s_capturePulseUs <= 2000)
    mySwitch.setProtocol(receivedProtocol, s_capturePulseUs);
  else
    mySwitch.setProtocol(receivedProtocol);
  mySwitch.setRepeatTransmit(kSendRepeats);
  ELECHOUSE_cc1101.SetTx();
  uint8_t marc = 0;
  const bool txReady = cc1101WaitTx(&marc);
  Serial.printf("[replay] TX %.2fMHz val=%lu bits=%u proto=%u pulse=%u marcstate=0x%02X %s\n",
    subghz_frequency_list[s_captureFreqIdx]/1000000.0,(unsigned long)receivedValue,
    receivedBitLength, receivedProtocol, s_capturePulseUs, marc,
    txReady ? "TX" : "NOT-TX, aborting");
  if (!txReady) { // honest failure: nothing was transmitted
    s_sending = true; // replayFinishSend clears it + restores RX
    replayFinishSend(false);
    return;
  }
  s_sending = true;
  mySwitch.send(receivedValue, receivedBitLength); // continuous, no interleaving
  s_sendRepeat = kSendRepeats;
  const uint8_t marcAfter = cc1101MarcState();
  Serial.printf("[replay] marcstate after send=0x%02X\n", marcAfter);
  replayFinishSend(marcAfter == 0x13 || marcAfter == 0x14);
}

void do_sampling() {
  // Mark 1.34 ROOT-CAUSE FIX for the missing 1.33 spectrum:
  // 1.33 called tft.setWindow() BEFORE tft.startWrite(). Per
  // TFT_eSPI, setWindow() requires begin_tft_write() first ("Chip
  // select stays low, call begin_tft_write first. Use
  // setAddrWindow() from sketches"); with CS high the display
  // ignored CASET/PASET/RAMWR, so pushColors streamed the row
  // into whatever window was previously set and the graph area
  // never received a single pixel. Order is now startWrite ->
  // setWindow -> pushColors -> endWrite (CS low throughout).
  // Also fixed: EWMA seeded at -50 while samples are rssi+100
  // (~0..50), so every frame began with a huge fake ramp that
  // inflated attenuation and dimmed the real graph; vImag seeded
  // 1 instead of 0; idle bins mapped to palette[0]=black, so a
  // quiet band looked like no spectrum at all. Now: float FFT,
  // per-frequency bin colours with a brightness floor, 2px-tall
  // rows (bigger spectrum), attenuation fast-attack/slow-decay.
  constexpr uint16_t kFftN = 128;
  const int graphH = subghzContentBottom() - kReplayGraphY;
  if (graphH < 2) return;
  const int bands = graphH / 2;
  if (epochSUB >= (unsigned)bands) epochSUB = 0;
  replayBuildSpectrumLut();
  int rssi = ELECHOUSE_cc1101.getRssi();
  float ewmaRSSI = (float)(rssi + 100); // seed in sample units
  micro_s = micros();
  for (int i = 0; i < kFftN; i++) {
    // RSSI stride 2: the CC1101 RSSI register does not change
    // meaningfully at 5kHz; sampling every other point halves
    // the SPI reads in this 25ms loop.
    if ((i & 1) == 0) rssi = ELECHOUSE_cc1101.getRssi();
    ewmaRSSI = (0.2f * (float)(rssi + 100)) + (0.8f * ewmaRSSI);
    vRealSUB[i] = ewmaRSSI * 2.0f;
    vImagSUB[i] = 0.0f;
    while (micros() < micro_s + sampling_period) {}
    micro_s += sampling_period;
    if ((i & 31) == 31) yield(); // let touch/sound tasks breathe
  }
  float mean = 0.0f;
  for (uint16_t i = 0; i < kFftN; i++) mean += vRealSUB[i];
  mean /= (float)kFftN;
  for (uint16_t i = 0; i < kFftN; i++) vRealSUB[i] -= mean;
  FFTSUB.windowing(vRealSUB, kFftN, FFTWindow::Hamming, FFTDirection::Forward);
  FFTSUB.compute(vRealSUB, vImagSUB, kFftN, FFTDirection::Forward);
  FFTSUB.complexToMagnitude(vRealSUB, vImagSUB, kFftN);
  static uint16_t row[240];
  float maxRaw = 0.0f;
  for (int j = 0; j < kSpecBins; j++) {
    const float mag = vRealSUB[j] * 2.0f; // 128-pt mag ~half of 256-pt
    if (mag > maxRaw) maxRaw = mag;
    int lvl = (int)(mag / attenuation_num * (float)(kSpecLevels - 1) / 127.0f);
    if (lvl > kSpecLevels - 1) lvl = kSpecLevels - 1;
    if (lvl < 0) lvl = 0;
    const uint16_t color = s_specLut[j][lvl]; // per-frequency colour
    // All 64 bins fit the 240px row, mirrored around the centre:
    // each half is 120px, so bin j spans [j*120/64, (j+1)*120/64).
    const int x0 = (j * 120) / 64;
    const int x1 = ((j + 1) * 120) / 64;
    for (int x = x0; x < x1; x++) {
      row[120 + x] = color;
      row[119 - x] = color;
    }
  }
  const int y = kReplayGraphY + (int)epochSUB * 2;
  // CS low for the whole window+stream (the 1.33 bug was CS high
  // during setWindow). Two pushes fill the 240x2 window.
  tft.startWrite();
  tft.setWindow(0, y, 239, y + 1);
  tft.pushColors(row, 240);
  tft.pushColors(row, 240);
  tft.endWrite();
  epochSUB++;
  const float tattenuation = maxRaw / 127.0f;
  if (tattenuation > attenuation_num) {
    attenuation_num = tattenuation; // fast attack on loud signal
  } else {
    attenuation_num *= 0.99f; // decay: never permanently dim
    if (attenuation_num < 4.0f) attenuation_num = 4.0f;
  }
}

void readProfileCount() {
    EEPROM.get(ADDR_PROFILE_COUNT, profileCount);
    if (profileCount > MAX_PROFILES) profileCount = 0;
}

void saveProfile() {
    readProfileCount();

    if (profileCount >= MAX_PROFILES) {

        String err, outPath;
        if (exportProfilesToSD(outPath, &err)) {
            clearProfilesInEeprom();
            profileCount = 0;

            syncCurrentProfilesToSD(nullptr);
        } else {
            subghzClearBody(TFT_BLACK);
            tft.setTextSize(1);
            tft.setCursor(10, 30 + yshift);
            tft.setTextColor(UI_WARN, FEATURE_BG);
            tft.print("Storage full!");
            tft.setCursor(10, 45 + yshift);
            tft.setTextColor(UI_TEXT, FEATURE_BG);
            tft.print("Insert SD / export fail");
            tft.setCursor(10, 60 + yshift);
            tft.print(err);
            uiDrawn = false;
            runUI();
            subghzRedrawNavChrome();
            if (!subghzWaitWithNav(2000)) {
              return;
            }
            replayRestoreStatusPanel();
            float currentBatteryVoltage = readBatteryVoltage();
            drawStatusBar(currentBatteryVoltage, true);
            uiDrawn = false;
            runUI();
            subghzRedrawNavChrome();
            return;
        }
    }

    if (profileCount < MAX_PROFILES) {

        String customName = getUserInputName();

        tft.setTextSize(1);

        Profile newProfile;
        newProfile.frequency = subghz_frequency_list[s_captureValid ? s_captureFreqIdx : currentFrequencyIndex]; // Mark 1.24
        newProfile.value = (uint32_t)receivedValue;
        newProfile.bitLength = (uint16_t)receivedBitLength;
        newProfile.protocol = subghzPackProfileProtocol(receivedProtocol, s_capturePulseUs); // Mark 1.33 keep pulse
        strncpy(newProfile.name, customName.c_str(), MAX_NAME_LENGTH - 1);
        newProfile.name[MAX_NAME_LENGTH - 1] = '\0';

        int addr = ADDR_PROFILE_START + (profileCount * PROFILE_SIZE);
        EEPROM.put(addr, newProfile);
        profileCount++;
        EEPROM.put(ADDR_PROFILE_COUNT, profileCount);
        EEPROM.commit(); // single commit for profile + count
        s_freqPersistPending = false; // Mark 1.33 that commit flushed it

        syncCurrentProfilesToSD(nullptr);

        subghzClearBody(TFT_BLACK);
        tft.setCursor(10, 30 + yshift);
        tft.print("Profile saved!");
        tft.setCursor(10, 40 + yshift);
        tft.print("Name: ");
        tft.print(newProfile.name);
        tft.setCursor(10, 50 + yshift);
        tft.print("Profiles saved: ");
        tft.println(profileCount);

    } else {
        subghzClearBody(TFT_BLACK);
        tft.setTextSize(1);
        tft.setCursor(10, 30 + yshift);
        tft.setTextColor(UI_TEXT, FEATURE_BG);
        tft.print("Profile storage full!");
    }

    uiDrawn = false;
    runUI();
    subghzRedrawNavChrome();
    if (!subghzWaitWithNav(2000)) {
      return;
    }
    replayRestoreStatusPanel();
    float currentBatteryVoltage = readBatteryVoltage();
    drawStatusBar(currentBatteryVoltage, true);
    uiDrawn = false;
    runUI();
    subghzRedrawNavChrome();
}

void loadProfileCount() {

    readProfileCount();
}

void runUI() {

    #define STATUS_BAR_Y_OFFSET 20
    #define STATUS_BAR_HEIGHT 16
    #define ICON_SIZE 16
    #define ICON_NUM 6

    static int iconX[ICON_NUM] = {90, 130, 170, 210, 50, 10};
    static int iconY = STATUS_BAR_Y_OFFSET;

    static const unsigned char* icons[ICON_NUM] = {
        bitmap_icon_sort_up_plus,
        bitmap_icon_sort_down_minus,
        bitmap_icon_antenna,
        bitmap_icon_floppy,
        bitmap_icon_random,
        bitmap_icon_go_back
    };

    if (!uiDrawn) {
        tft.fillRect(0, STATUS_BAR_Y_OFFSET, SCREEN_WIDTH, STATUS_BAR_HEIGHT, DARK_GRAY);

        for (int i = 0; i < ICON_NUM; i++) {
            if (icons[i] != NULL) {
                tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, UI_ICON);
            }
        }
        tft.drawFastHLine(0, 19, 240, UI_LINE);
        tft.drawFastHLine(0, STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT, 240, UI_LINE);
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
                    replayFreqNext(); // Mark 1.33 click + debounced persist
                    break;
                case 1:
                    replayFreqPrev(); // Mark 1.33 click + debounced persist
                    break;
                case 2:
                    sendSignal();
                    break;
                case 3:
                    saveProfile();
                    break;
                case 4:
                    replayToggleAuto(); // Mark 1.33 click sound included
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

void ReplayAttackSetup() {
  s_sending = false; s_sendRepeat = 0;
  if (!rfModuleCheckOrWarn(true)) { feature_exit_requested = true; return; } // Mark 1.21: absent module -> exit, no Init hang
  pauseBackgroundRadioTasks();
  setTouchButtonInputEnabled(true);
  subghzSetReplayNavLabels();

  replayDisarmReceive();
  mySwitch.resetAvailable();

  reclaimSharedSpiBus();
#if defined(SD_CS)
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
#endif
#if defined(CC1101_CS)
  pinMode(CC1101_CS, OUTPUT);
  digitalWrite(CC1101_CS, HIGH);
#endif

  ELECHOUSE_cc1101.setSpiPin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, CC1101_CS);
  // Mark 1.24: only GDO0 (GPIO8) wired; no setGDO(8,8)

  EEPROM.begin(EEPROM_SIZE);
  s_freqPersistPending = false; // stale staging from a prior session is void
  readProfileCount();

  EEPROM.get(ADDR_VALUE, receivedValue);
  EEPROM.get(ADDR_BITLEN, receivedBitLength);
  EEPROM.get(ADDR_PROTO, receivedProtocol);
  EEPROM.get(ADDR_FREQ, currentFrequencyIndex);
  { uint16_t magic = 0; EEPROM.get(ADDR_CAPTURE_MAGIC, magic);
    EEPROM.get(ADDR_CAPTURE_PULSE, s_capturePulseUs);
    EEPROM.get(ADDR_CAPTURE_FREQ, s_captureFreqIdx);
    // Mark 1.24: erased/foreign EEPROM (bits=65535) froze Send ~12min.
    s_captureValid = (magic == CAPTURE_MAGIC) &&
      replayLooksLikeRealDecode(receivedValue, receivedBitLength, receivedProtocol) &&
      s_captureFreqIdx < freqCount();
    if (!s_captureValid) { receivedValue = 0; receivedBitLength = 0; receivedProtocol = 0; s_capturePulseUs = 0; }
  }

  const uint16_t freqCount = (uint16_t)(sizeof(subghz_frequency_list) / sizeof(subghz_frequency_list[0]));
  if (currentFrequencyIndex >= freqCount) currentFrequencyIndex = 0;

  // Mark 1.29: capture is automatic on entry. Start on the captured
  // freq if known, else 434.42 (his remote / most common), then sweep
  // common-first. Manual Freq-/+ still stops scan.
  if (s_captureValid && s_captureFreqIdx < freqCount) currentFrequencyIndex = s_captureFreqIdx;
  else if (currentFrequencyIndex == 0) currentFrequencyIndex = 12; // 434.42, was 300.00 dead default
  autoScanEnabled = true;
  replayBeginAutoScan();

  subghzClearBody(TFT_BLACK);
  tft.setRotation(TFT_ROTATION);

  drawStatusBar(readBatteryVoltage(), true);
  subghzRedrawNavChrome();
  setupTouchscreen();

#if HAS_PCF8574_BUTTONS
  pcf.pinMode(BTN_LEFT, INPUT_PULLUP);
  pcf.pinMode(BTN_RIGHT, INPUT_PULLUP);
  pcf.pinMode(BTN_UP, INPUT_PULLUP);
  pcf.pinMode(BTN_DOWN, INPUT_PULLUP);
  pcf.pinMode(BTN_SELECT, INPUT_PULLUP);
#endif

  sampling_period = round(1000000*(1.0/FrequencySUB));

  // Mark 1.34: per-frequency spectrum LUT (built once, values are
  // clamped RGB565 components -- the 1.23 overflow cannot recur).
  replayBuildSpectrumLut();
  epochSUB = 0; attenuation_num = 4.0f; // fresh, bright graph each entry

  replayInvalidateDisplay();
  updateDisplay();
  uiDrawn = false;
  subghzRedrawNavChrome();

  /* Bring radio up after UI/SPI activity so first entry RX matches re-entry. */
  ELECHOUSE_cc1101.Init();
  ELECHOUSE_cc1101.setCCMode(0);
  ELECHOUSE_cc1101.setModulation(2);
  ELECHOUSE_cc1101.setRxBW(500.0);

  pinMode(REPLAY_RX_PIN, INPUT);
  pinMode(REPLAY_TX_PIN, INPUT);

  tuneToIndex(currentFrequencyIndex, false);
  mySwitch.setReceiveTolerance(replayFreqIsLowBand(currentFrequencyIndex) ? 50 : 40);
  mySwitch.setRepeatTransmit(8);

  delay(50);
  replayArmReceive();
  soundPlay(SoundFx::ScanStart); // Mark 1.29 entry = scanning
  replayInvalidateDisplay(); updateDisplay();
  // Mark 1.34: pre-fill the waterfall with the idle per-frequency
  // colours so the spectrum area is visibly alive from the first
  // frame instead of filling in row by row over ~3 seconds.
  {
    const int graphH = subghzContentBottom() - kReplayGraphY;
    if (graphH > 2) {
      static uint16_t idleRow[240];
      for (int j = 0; j < kSpecBins; j++) {
        const int x0 = (j * 120) / 64;
        const int x1 = ((j + 1) * 120) / 64;
        for (int x = x0; x < x1; x++) {
          idleRow[120 + x] = s_specLut[j][0];
          idleRow[119 - x] = s_specLut[j][0];
        }
      }
      tft.startWrite();
      tft.setWindow(0, kReplayGraphY, 239, kReplayGraphY + graphH - 1);
      for (int r = 0; r < graphH; r++) tft.pushColors(idleRow, 240);
      tft.endWrite();
    }
  }
}

void ReplayAttackLoop() {

    if (feature_active && (feature_exit_requested || featureExitButtonPressed())) {
        replayDisarmReceive();
        feature_exit_requested = true;
        return;
    }

    maintainTouchNavBar();
    runUI();
    if (uiDrawn) {
      tft.drawFastHLine(0, 19, 240, UI_LINE);
      tft.drawFastHLine(0, 35, 240, UI_LINE); // Mark 1.31 was clipping freq top
      if (s_replayDisp.valid) {
        replayDrawStatusSeparator();
      }
    }
    replayHandleNavButtons();

    static unsigned long lastDebounceTime = 0;
    const unsigned long debounceDelay = 200;

    static bool prevLeft = false, prevRight = false, prevUp = false, prevDown = false;
    const bool leftPressed  = isPhysicalButtonPressed(BTN_LEFT);
    const bool rightPressed = isPhysicalButtonPressed(BTN_RIGHT);
    const bool upPressed    = isPhysicalButtonPressed(BTN_UP);
    const bool downPressed  = isPhysicalButtonPressed(BTN_DOWN);

    replayBeepPoll();

    if (notifActive && notifHideAtMs && (int32_t)(millis()-notifHideAtMs) >= 0) {
      hideNotification(); notifActive = false;
      subghzClearBody(TFT_BLACK); uiDrawn=false; replayInvalidateDisplay();
      drawStatusBar(readBatteryVoltage(), true); runUI(); updateDisplay(); subghzRedrawNavChrome();
    }
    if (notifActive && isNotificationVisible()) {
      replayHandleNavButtons(); // Send/Exit/Freq stay live during notice
      int x, y;
      if (readTouchXY(x, y)) {
        NotificationAction act = notificationHandleTouch(x, y);
        if (act == NotificationAction::Save) {
          notifActive = false;

          subghzClearBody(TFT_BLACK);
          uiDrawn = false;
          replayInvalidateDisplay();
          float v = readBatteryVoltage();
          drawStatusBar(v, true);
          runUI();
          updateDisplay();
          subghzRedrawNavChrome();

          autoScanEnabled = false;
          saveProfile();

          subghzClearBody(TFT_BLACK);
          uiDrawn = false;
          replayInvalidateDisplay();
          v = readBatteryVoltage();
          drawStatusBar(v, true);
          runUI();
          updateDisplay();
          subghzRedrawNavChrome();
        } else if (act == NotificationAction::Ok || act == NotificationAction::Close) {
          notifActive = false;

          lastDetectAlertMs = millis();
          lastDetectAlertFreq = currentFrequencyIndex;
          lockUntilMs = millis() + 1500;
          rssiHot = true;

          subghzClearBody(TFT_BLACK);
          uiDrawn = false;
          replayInvalidateDisplay();
          float v = readBatteryVoltage();
          drawStatusBar(v, true);
          runUI();
          updateDisplay();
          subghzRedrawNavChrome();
        }
      }

      return;
    } else if (notifActive && !isNotificationVisible()) {

      notifActive = false;
      subghzClearBody(TFT_BLACK);
      uiDrawn = false;
      replayInvalidateDisplay();
      float v = readBatteryVoltage();
      drawStatusBar(v, true);
      runUI();
      updateDisplay();
      subghzRedrawNavChrome();
    }

    if (rightPressed && !prevRight && millis() - lastDebounceTime > debounceDelay) {
        replayFreqNext();
        lastDebounceTime = millis();
    }
    if (leftPressed && !prevLeft && millis() - lastDebounceTime > debounceDelay) {
        replayFreqPrev();
        lastDebounceTime = millis();
    }
    if (upPressed && !prevUp && millis() - lastDebounceTime > debounceDelay) {
        autoScanEnabled = false;
        replayClearScanLock();
        sendSignal();
        lastDebounceTime = millis();
    }
    if (downPressed && !prevDown && millis() - lastDebounceTime > debounceDelay) {
        replayToggleAuto(); // Mark 1.29
        lastDebounceTime = millis();
    }

    prevLeft = leftPressed;
    prevRight = rightPressed;
    prevUp = upPressed;
    prevDown = downPressed;

    if (autoScanEnabled) {
      const uint32_t now = millis();
      const bool scanLocked = (lockUntilMs != 0 && (int32_t)(now - lockUntilMs) < 0);

      if (!scanLocked && !mySwitch.available() && // Mark 1.29 decode first
          (lastHopMs == 0 || (now - lastHopMs) >= replayScanDwellMs())) {
        const uint16_t fromIdx = currentFrequencyIndex;
        s_scanPos = (uint8_t)((s_scanPos + 1) % sizeof(kScanOrder));
        scanIndex = kScanOrder[s_scanPos]; // Mark 1.29 common-first
        replayScanHopTo(scanIndex, fromIdx);
        lastHopMs = now;
        rssiHot = false;
      }

      replaySampleRssiForScan(now);
    }

    // Periodic RSSI/bar refresh in BOTH modes: this used to live
    // inside the autoScan block, so in Manual the RSSI value and
    // bar froze at whatever they showed when scan stopped (or at
    // capture) while the spectrum kept moving. updateDisplay()
    // only redraws changed cells and never retunes, so the same
    // 250 ms cadence is safe for RCSwitch decode in Manual too.
    {
      const uint32_t now = millis();
      if (lastUiScanUpdateMs == 0 || (now - lastUiScanUpdateMs) >= UI_SCAN_UPDATE_MS) {
        updateDisplay();
        lastUiScanUpdateMs = now;
      }
    }

    replayFlushFreqPersist(); // Mark 1.33 debounced EEPROM commit
    do_sampling(); // Mark 1.34 bigger Replay spectrum, live during scan
    delay(1); // Mark 1.34 was 10ms: pure frame-rate loss after 25ms sampling

    if (mySwitch.available()) {
        const uint32_t val = mySwitch.getReceivedValue();
        const uint16_t bits = mySwitch.getReceivedBitlength();
        const uint16_t proto = mySwitch.getReceivedProtocol();
        mySwitch.resetAvailable();

        const uint32_t now = millis();
        const unsigned int pulseUs = mySwitch.getReceivedDelay();
        // Mark 1.24: structurally valid decode always accepted+locked;
        // old post-hoc RSSI/dwell gate discarded real bursts.
        const bool validDecode = replayLooksLikeRealDecode(val, bits, proto);

        /* Consistent-capture lock: first valid decode is accepted
         * (a short remote tap must still capture), then for 3 s
         * only the same value/bits/protocol/frequency may refine
         * it -- a stray noise decode cannot overwrite the capture
         * before Send. Pulse outliers fall back to the protocol
         * default instead of replaying a mistimed train. */
        const bool sameCapture = s_captureValid && val == receivedValue &&
            bits == receivedBitLength && proto == receivedProtocol &&
            currentFrequencyIndex == s_captureFreqIdx;
        const bool lockActive = s_captureValid && s_captureLockUntilMs != 0 &&
            (int32_t)(now - s_captureLockUntilMs) < 0 && !autoScanEnabled;
        if (validDecode && lockActive && !sameCapture) {
          Serial.printf("[replay] ignoring inconsistent decode val=%lu during capture lock\n",
                        (unsigned long)val);
        } else if (validDecode) {
          static const uint16_t kProtoPulse[] =
              {0,350,650,100,380,500,450,150,200,200,365,270,320};
          uint16_t pulse = (pulseUs >= 50 && pulseUs <= 2000) ? (uint16_t)pulseUs : 0;
          if (pulse && proto >= 1 && proto <= 12) {
            const uint16_t def = kProtoPulse[proto];
            if (pulse < def * 3 / 5 || pulse > def * 8 / 5) pulse = 0; // outlier -> default
          }
          if (sameCapture) {
            if (s_captureHits < 255) s_captureHits++;
            if (pulse && s_capturePulseUs)
              pulse = (uint16_t)(((uint32_t)s_capturePulseUs + pulse) / 2);
            else if (!pulse) pulse = s_capturePulseUs;
          } else {
            s_captureHits = 1;
          }
          receivedValue = val;
          receivedBitLength = bits;
          receivedProtocol = proto;
          s_captureFreqIdx = currentFrequencyIndex; // snapped list freq, manual lock below
          s_capturePulseUs = pulse;
          s_captureValid = true;
          s_captureLockUntilMs = now + 3000;
          Serial.printf("[replay] capture hits=%u val=%lu bits=%u proto=%u pulse=%u freq=%.2f\n",
                        s_captureHits, (unsigned long)val, bits, proto,
                        s_capturePulseUs,
                        subghz_frequency_list[s_captureFreqIdx] / 1000000.0);
          { // Persist only on change: re-decoding the same capture
            // must not commit flash again.
            uint16_t oldMagic = 0, oldPulse = 0, oldFreq = 0, oldBits = 0, oldProto = 0;
            unsigned long oldValue = 0;
            EEPROM.get(ADDR_CAPTURE_MAGIC, oldMagic);
            EEPROM.get(ADDR_CAPTURE_PULSE, oldPulse);
            EEPROM.get(ADDR_CAPTURE_FREQ, oldFreq);
            EEPROM.get(ADDR_VALUE, oldValue);
            EEPROM.get(ADDR_BITLEN, oldBits);
            EEPROM.get(ADDR_PROTO, oldProto);
            if (oldMagic != CAPTURE_MAGIC || oldPulse != s_capturePulseUs ||
                oldFreq != s_captureFreqIdx || oldValue != receivedValue ||
                oldBits != receivedBitLength || oldProto != receivedProtocol) {
              uint16_t magic = CAPTURE_MAGIC;
              EEPROM.put(ADDR_CAPTURE_MAGIC, magic);
              EEPROM.put(ADDR_CAPTURE_PULSE, s_capturePulseUs);
              EEPROM.put(ADDR_CAPTURE_FREQ, s_captureFreqIdx);
              EEPROM.put(ADDR_VALUE, receivedValue);
              EEPROM.put(ADDR_BITLEN, receivedBitLength);
              EEPROM.put(ADDR_PROTO, receivedProtocol);
              EEPROM.commit();
              s_freqPersistPending = false; // that commit flushed it
            }
          }

          soundPlay(SoundFx::Capture); // Mark 1.29 manual capture was silent
          autoScanEnabled = false; // captured: hold freq, banner says TAP SEND
          replayInvalidateDisplay();
          updateDisplay();

          if (false) {
            lockUntilMs = now + LOCK_HOLD_MS;
            scanIndex = currentFrequencyIndex;
            rssiHot = false;
            rssiDetectStreak = 0;

            EEPROM.put(ADDR_FREQ, currentFrequencyIndex);
            EEPROM.commit();
            replayShowDetectNotice("DECODE", ELECHOUSE_cc1101.getRssi());
          }
        }
    }

  }

void ReplayAttackExit() {
  s_sending = false; s_sendRepeat = 0;
  replayFlushFreqPersist(true); // Mark 1.33 never lose the last freq
  // Mark 1.22: unconditional exit cleanup (both menu paths).
  replayDisarmReceive();
  ELECHOUSE_cc1101.setSidle();
  pinMode(CC1101_CS, OUTPUT);
  digitalWrite(CC1101_CS, HIGH);
  pinMode(SUBGHZ_RX_PIN, INPUT); // GPIO8 on NM-CYD-C5
  pinMode(SUBGHZ_TX_PIN, INPUT);
}

}

namespace SavedProfile {

void updateDisplay();
void runUI();
void transmitProfile(int index);
void deleteProfile(int index);

static bool uiDrawn = false;

#define EEPROM_SIZE 1440

#define ADDR_PROFILE_COUNT 1296
#define ADDR_PROFILE_START 1300
#define MAX_PROFILES       5
#define MAX_NAME_LENGTH    16

#define SCREEN_WIDTH 240
#define SCREEN_HEIGHT 320

RCSwitch mySwitch = RCSwitch();
static bool s_profileRxArmed = false; // Mark 1.22
struct __attribute__((packed)) Profile {
    uint32_t frequency;
    uint32_t value;
    uint16_t bitLength;
    uint16_t protocol;
    char name[MAX_NAME_LENGTH];
};

#define PROFILE_SIZE sizeof(Profile)

uint16_t profileCount = 0;
uint16_t currentProfileIndex = 0;

int yshift = 16;

static std::vector<SubGhzFileEntry> sdFiles;
static uint16_t sdTotalProfiles = 0;
static String sdLastErr = "";
static String selectedPath = "";
static uint16_t selectedLocalIdx = 0;
static Profile selectedProfile{};
static bool selectedValid = false;

static constexpr uint8_t ITEMS_PER_PAGE = 7;
static constexpr int PROFILE_PAD_X = 10;
static constexpr int LIST_X = PROFILE_PAD_X;
static constexpr int LIST_W = 220;

static constexpr int PROFILE_HEADER_Y = 50;
static constexpr int PROFILE_HEADER_H = 14;
static constexpr int LIST_Y = PROFILE_HEADER_Y + PROFILE_HEADER_H + 2;
static constexpr int ROW_H  = 18;
static constexpr int PROFILE_LINE_H = 14;
static constexpr int PROFILE_LINE_GAP = 3;
static constexpr int PROFILE_LINE_STEP = PROFILE_LINE_H + PROFILE_LINE_GAP;
static constexpr int PROFILE_INFO_LINES = 4;
static constexpr int PROFILE_INFO_CONTENT_H =
    PROFILE_LINE_STEP * (PROFILE_INFO_LINES - 1) + PROFILE_LINE_H;
static constexpr int PROFILE_LABEL_X = PROFILE_PAD_X;
static constexpr int PROFILE_VALUE_X = 50;
static constexpr int PROFILE_COL2_LABEL_X = 130;
static constexpr int PROFILE_COL2_VALUE_X = 165;

static constexpr int UI_GAP_Y = 6;

static int profileBottomY() {
  return subghzContentBottom();
}

static int profileListBottom() {
  return LIST_Y + (ITEMS_PER_PAGE * ROW_H);
}

static int profileDetailsY() {
  const int areaTop = profileListBottom();
  const int areaBottom = profileBottomY();
  const int areaH = areaBottom - areaTop;
  if (areaH <= PROFILE_INFO_CONTENT_H) {
    return areaTop + UI_GAP_Y;
  }
  return areaTop + (areaH - PROFILE_INFO_CONTENT_H) / 2;
}

static void profileClearContentArea(uint16_t color = TFT_BLACK) {
  const int top = 40;
  const int h = subghzContentBottom() - top;
  if (h > 0) {
    tft.fillRect(0, top, 240, h, color);
  }
}

static void profileRestoreChrome() {
  drawStatusBar(readBatteryVoltage(), true);
  uiDrawn = false;
  updateDisplay();
  runUI();
  subghzRedrawNavChrome();
}

static void updateSelectionUI(uint16_t oldIndex, bool forceListRedraw = false);

static uint16_t cachedPageStart = 0xFFFF;
static SubGhzProfile cachedPage[ITEMS_PER_PAGE]{};
static bool cachedOk[ITEMS_PER_PAGE]{};
static bool cacheDirty = true;

static bool deleteArmed = false;
static uint32_t deleteArmUntilMs = 0;

static void refreshSdIndex(bool keepSelection = true) {
    uint16_t oldIdx = currentProfileIndex;
    String err;
    if (!listAllProfileFiles(sdFiles, &err)) {
        sdFiles.clear();
        sdTotalProfiles = 0;
        currentProfileIndex = 0;
        selectedValid = false;
        sdLastErr = err;
        cacheDirty = true;
        return;
    }
    sdLastErr = "";
    sdTotalProfiles = totalProfilesInIndex(sdFiles);
    if (sdTotalProfiles == 0) {
        currentProfileIndex = 0;
        selectedValid = false;
        sdLastErr = "No profiles found";
        cacheDirty = true;
        return;
    }
    if (keepSelection) currentProfileIndex = oldIdx;
    if (currentProfileIndex >= sdTotalProfiles) currentProfileIndex = (uint16_t)(sdTotalProfiles - 1);
    selectedValid = false;
    cacheDirty = true;
}

static bool loadSelectedFromSd(String* errOut = nullptr) {
    if (sdTotalProfiles == 0) { selectedValid = false; return false; }
    if (!locateGlobalIndex(sdFiles, currentProfileIndex, selectedPath, selectedLocalIdx)) {
        selectedValid = false; if (errOut) *errOut="Locate failed"; return false;
    }
    SubGhzProfile p{};
    if (!readProfileAt(selectedPath, selectedLocalIdx, p, errOut)) {
        selectedValid = false; return false;
    }

    selectedProfile.frequency = p.frequency;
    selectedProfile.value = p.value;
    selectedProfile.bitLength = p.bitLength;
    selectedProfile.protocol = p.protocol;
    memcpy(selectedProfile.name, p.name, MAX_NAME_LENGTH);
    selectedProfile.name[MAX_NAME_LENGTH - 1] = '\0';
    selectedValid = true;
    return true;
}

static uint16_t pageStartForIndex(uint16_t idx) {
  return (uint16_t)((idx / ITEMS_PER_PAGE) * ITEMS_PER_PAGE);
}

static void ensurePageCache() {
  if (sdTotalProfiles == 0) return;
  uint16_t start = pageStartForIndex(currentProfileIndex);
  if (!cacheDirty && cachedPageStart == start) return;
  cachedPageStart = start;
  for (uint8_t i = 0; i < ITEMS_PER_PAGE; i++) {
    cachedOk[i] = false;
    uint16_t globalIdx = (uint16_t)(start + i);
    if (globalIdx >= sdTotalProfiles) continue;
    String pth; uint16_t li = 0;
    if (!locateGlobalIndex(sdFiles, globalIdx, pth, li)) continue;
    String err;
    cachedOk[i] = readProfileAt(pth, li, cachedPage[i], &err);
    if (!cachedOk[i]) memset(&cachedPage[i], 0, sizeof(SubGhzProfile));
  }
  cacheDirty = false;
}

static void drawHeaderLine() {
  const int hy = PROFILE_HEADER_Y;
  tft.fillRect(LIST_X, hy, LIST_W, PROFILE_HEADER_H, TFT_BLACK);
  tft.setTextColor(UI_WARN, FEATURE_BG);
  tft.setCursor(LIST_X, hy);
  tft.printf("Profile %d/%d", (int)currentProfileIndex + 1, (int)sdTotalProfiles);
}

static void profileSelectNext() {
  if (sdTotalProfiles == 0) {
    return;
  }
  soundPlay(SoundFx::Move); // Mark 1.33 click
  uint16_t oldIdx = currentProfileIndex;
  currentProfileIndex = (uint16_t)((currentProfileIndex + 1) % sdTotalProfiles);
  selectedValid = false;
  updateSelectionUI(oldIdx, false);
}

static void profileSelectPrev() {
  if (sdTotalProfiles == 0) {
    return;
  }
  soundPlay(SoundFx::Move); // Mark 1.33 click
  uint16_t oldIdx = currentProfileIndex;
  currentProfileIndex = (uint16_t)((currentProfileIndex + sdTotalProfiles - 1) % sdTotalProfiles);
  selectedValid = false;
  updateSelectionUI(oldIdx, false);
}

static void profileRefreshSd() {
  refreshSdIndex(true);
  selectedValid = false;
  cacheDirty = true;
  deleteArmed = false;
  updateDisplay();
}

void profileHandleNavButtons() {
  if (!featureHasTouchNavBar()) {
    return;
  }

  if (isTouchNavButtonPressedEdge(BTN_SELECT)) {
    feature_exit_requested = true;
    return;
  }
  if (isTouchNavButtonPressedEdge(BTN_UP)) {
    profileSelectPrev();
    subghzWaitNavRelease(BTN_UP);
  }
  if (isTouchNavButtonPressedEdge(BTN_DOWN)) {
    profileSelectNext();
    subghzWaitNavRelease(BTN_DOWN);
  }
  if (isTouchNavButtonPressedEdge(BTN_RIGHT)) {
    if (sdTotalProfiles > 0) {
      transmitProfile(currentProfileIndex);
    }
    subghzWaitNavRelease(BTN_RIGHT);
  }
  if (isTouchNavButtonPressedEdge(BTN_LEFT)) {
    if (sdTotalProfiles > 0) {
      deleteProfile(currentProfileIndex);
    }
    subghzWaitNavRelease(BTN_LEFT);
  }
}

static void drawRow(uint16_t pageStart, uint8_t row) {
  uint16_t globalIdx = (uint16_t)(pageStart + row);
  if (globalIdx >= sdTotalProfiles) return;

  bool isSel = (globalIdx == currentProfileIndex);
  int y = LIST_Y + (row * ROW_H);

  uint16_t bg = isSel ? DARK_GRAY : TFT_BLACK;
  uint16_t fg = isSel ? UI_WARN : UI_DIM_TEXT;
  tft.fillRect(LIST_X, y, LIST_W, ROW_H - 1, bg);
  tft.setTextColor(fg, bg);
  tft.setCursor(LIST_X + 2, y + 4);
  tft.printf("%2d.", (int)globalIdx + 1);
  tft.setCursor(LIST_X + 34, y + 4);

  if (cachedOk[row]) {

    char nameBuf[17];
    memcpy(nameBuf, cachedPage[row].name, 16);
    nameBuf[16] = '\0';
    String nm = String(nameBuf);
    if (nm.length() > 10) nm = nm.substring(0, 10);
    tft.print(nm);

    char fbuf[16];
    snprintf(fbuf, sizeof(fbuf), "%.2f", cachedPage[row].frequency / 1000000.0);
    int tw = tft.textWidth(fbuf, 1);
    tft.setCursor(LIST_X + LIST_W - 4 - tw, y + 4);
    tft.print(fbuf);
  } else {
    tft.print("<?>");
  }
}

static void drawListPage(uint16_t pageStart) {
  ensurePageCache();

  tft.fillRect(LIST_X, LIST_Y, LIST_W, (ITEMS_PER_PAGE * ROW_H), TFT_BLACK);
  for (uint8_t row = 0; row < ITEMS_PER_PAGE; row++) {
    if ((uint16_t)(pageStart + row) >= sdTotalProfiles) break;
    drawRow(pageStart, row);
  }
}

static void drawDetails() {
  const int detailsY = profileDetailsY();
  const int gapTop = profileListBottom();
  const int gapH = profileBottomY() - gapTop;
  if (gapH > 0) {
    tft.fillRect(LIST_X, gapTop, LIST_W, gapH, TFT_BLACK);
  }
  tft.drawFastHLine(LIST_X, profileListBottom(), LIST_W, UI_LINE);

  String err;
  if (!selectedValid) {
    loadSelectedFromSd(&err);
  }

  tft.setTextSize(1);
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  if (!selectedValid) {
    tft.setCursor(PROFILE_LABEL_X, detailsY);
    tft.print("Read failed:");
    tft.setCursor(PROFILE_VALUE_X, detailsY);
    tft.print(err);
    return;
  }

  tft.setCursor(PROFILE_LABEL_X, detailsY);
  tft.print("Name:");
  tft.setCursor(PROFILE_VALUE_X, detailsY);
  tft.print(selectedProfile.name);

  tft.setCursor(PROFILE_LABEL_X, detailsY + PROFILE_LINE_STEP);
  tft.print("Freq:");
  tft.setCursor(PROFILE_VALUE_X, detailsY + PROFILE_LINE_STEP);
  tft.printf("%.2f MHz", selectedProfile.frequency / 1000000.0);
  tft.setCursor(PROFILE_COL2_LABEL_X, detailsY + PROFILE_LINE_STEP);
  tft.print("Ptc:");
  tft.setCursor(PROFILE_COL2_VALUE_X, detailsY + PROFILE_LINE_STEP);
  tft.print(subghzProfileProtocol(selectedProfile.protocol)); // Mark 1.33 packed pulse

  tft.setCursor(PROFILE_LABEL_X, detailsY + (PROFILE_LINE_STEP * 2));
  tft.print("Val:");
  tft.setCursor(PROFILE_VALUE_X, detailsY + (PROFILE_LINE_STEP * 2));
  tft.print((unsigned long)selectedProfile.value);
  tft.setCursor(PROFILE_COL2_LABEL_X, detailsY + (PROFILE_LINE_STEP * 2));
  tft.print("Bit:");
  tft.setCursor(PROFILE_COL2_VALUE_X, detailsY + (PROFILE_LINE_STEP * 2));
  tft.print(selectedProfile.bitLength);

  tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
  tft.setCursor(PROFILE_LABEL_X, detailsY + (PROFILE_LINE_STEP * 3));
  tft.print("SRC:");
  tft.setCursor(PROFILE_VALUE_X, detailsY + (PROFILE_LINE_STEP * 3));
  if (selectedPath.endsWith("profiles_current.bin")) {
    tft.print("current");
  } else {
    const int slash = selectedPath.lastIndexOf('/');
    tft.print(slash >= 0 ? selectedPath.substring(slash + 1) : selectedPath);
  }

  if (deleteArmed && (int32_t)(millis() - deleteArmUntilMs) < 0) {
    int hintY = detailsY + (PROFILE_LINE_STEP * 4);
    if (hintY >= profileBottomY() - 12) {
      hintY = profileBottomY() - 12;
    }
    tft.setCursor(PROFILE_LABEL_X, hintY);
    tft.setTextColor(UI_WARN, FEATURE_BG);
    tft.print("Press Delete again to confirm");
  }
}

static void updateSelectionUI(uint16_t oldIndex, bool forceListRedraw) {
  if (sdTotalProfiles == 0) return;
  uint16_t oldPage = pageStartForIndex(oldIndex);
  uint16_t newPage = pageStartForIndex(currentProfileIndex);

  tft.startWrite();
  drawHeaderLine();

  if (forceListRedraw || oldPage != newPage) {
    drawListPage(newPage);
  } else {

    uint8_t oldRow = (uint8_t)(oldIndex - oldPage);
    uint8_t newRow = (uint8_t)(currentProfileIndex - newPage);
    ensurePageCache();

    drawRow(newPage, oldRow);
    drawRow(newPage, newRow);
  }

  drawDetails();
  tft.endWrite();
}

void updateDisplay() {

    tft.startWrite();
    const int bodyH = subghzContentBottom() - 40;
    if (bodyH > 0) {
      tft.fillRect(0, 40, 240, bodyH, TFT_BLACK);
    }

    if (sdTotalProfiles == 0) {
        tft.setTextSize(1);
        tft.setCursor(PROFILE_LABEL_X, PROFILE_HEADER_Y + PROFILE_LINE_H);
        tft.setTextColor(UI_TEXT, FEATURE_BG);
        if (sdLastErr.indexOf("SD not mounted") >= 0) {
          tft.print("SD card not inserted.");
        } else {
          tft.print("No profiles on SD.");
        }
        if (sdLastErr.length()) {
          tft.setCursor(PROFILE_LABEL_X, PROFILE_HEADER_Y + (PROFILE_LINE_H * 2));
          tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
          tft.print(sdLastErr);
        }
        tft.endWrite();
        return;
    }

    drawHeaderLine();
    drawListPage(pageStartForIndex(currentProfileIndex));
    drawDetails();
    tft.endWrite();
}

void transmitProfile(int index) {
    (void)index;
    String err;
    loadSelectedFromSd(&err);
    if (!selectedValid) return;
    Profile profileToSend = selectedProfile;
    // Mark 1.24 validate + bounded repeats (bogus profile froze Send)
    const uint16_t sendProtocol = subghzProfileProtocol(profileToSend.protocol); // Mark 1.33
    const uint16_t sendPulseUs = subghzProfilePulseUs(profileToSend.protocol);
    if (!profileToSend.value || profileToSend.bitLength < 8 || profileToSend.bitLength > 32 ||
        sendProtocol < 1 || sendProtocol > 12 ||
        profileToSend.frequency < 280000000UL || profileToSend.frequency > 960000000UL) { // Mark 1.25 freq validate
      profileClearContentArea(TFT_BLACK);
      tft.setTextSize(1); tft.setTextColor(UI_WARN, FEATURE_BG);
      tft.setCursor(10, 50); tft.print("Invalid profile - not sent");
      delay(800); profileRestoreChrome(); return;
    }
    profileClearContentArea(TFT_BLACK);
    tft.setTextSize(1); tft.setTextColor(UI_ICON, FEATURE_BG);
    tft.setCursor(10, 50); tft.print("Sending "); tft.print(profileToSend.name); tft.print("...");
    tft.setCursor(10, 70); tft.print("Value: "); tft.print(profileToSend.value);
    if (s_profileRxArmed) { mySwitch.disableReceive(); s_profileRxArmed = false; }
    ELECHOUSE_cc1101.setSidle();
    ELECHOUSE_cc1101.setMHZ(profileToSend.frequency / 1000000.0);
    ELECHOUSE_cc1101.setCCMode(0); ELECHOUSE_cc1101.setModulation(2); ELECHOUSE_cc1101.setPA(12);
    pinMode(SUBGHZ_TX_PIN, OUTPUT); digitalWrite(SUBGHZ_TX_PIN, LOW);
    mySwitch.enableTransmit(SUBGHZ_TX_PIN);
    if (sendPulseUs) mySwitch.setProtocol(sendProtocol, sendPulseUs); // Mark 1.33 saved pulse, like Replay Send
    else mySwitch.setProtocol(sendProtocol);
    soundPlay(SoundFx::Send);
    mySwitch.setRepeatTransmit(1);
    ELECHOUSE_cc1101.SetTx();
    uint8_t marc = 0;
    const bool txReady = cc1101WaitTx(&marc);
    Serial.printf("[profile] TX marcstate=0x%02X %s\n", marc,
                  txReady ? "TX" : "NOT-TX, aborting");
    int sentFrames = 0;
    if (txReady) {
      for (int r = 0; r < 8; r++) {
        if (feature_exit_requested || featureExitButtonPressed()) break;
        mySwitch.send(profileToSend.value, profileToSend.bitLength);
        sentFrames++;
        yield();
      }
    }
    mySwitch.disableTransmit();
    pinMode(SUBGHZ_TX_PIN, INPUT); pinMode(SUBGHZ_RX_PIN, INPUT);
    ELECHOUSE_cc1101.setSidle(); ELECHOUSE_cc1101.SetRx();
    mySwitch.enableReceive(SUBGHZ_RX_PIN);
    s_profileRxArmed = true;
    profileClearContentArea(TFT_BLACK);
    const bool sentOk = txReady && sentFrames > 0;
    tft.setTextColor(sentOk ? UI_ICON : UI_WARN, FEATURE_BG); tft.setCursor(10, 50);
    tft.print(sentOk ? "Done!" : "TX FAILED - check Switch 4");
    soundPlay(sentOk ? SoundFx::Success : SoundFx::Error);
    delay(400);
    profileRestoreChrome();
}

void loadProfileCount() {

    refreshSdIndex(true);
}

void printProfiles() {
    refreshSdIndex(false);
}

void deleteProfile(int index) {
    (void)index;
    if (sdTotalProfiles == 0) return;
    String err;
    loadSelectedFromSd(&err);
    if (!selectedValid) return;

    String path = selectedPath;
    uint16_t local = selectedLocalIdx;

    uint32_t now = millis();
    if (!deleteArmed || (int32_t)(now - deleteArmUntilMs) >= 0) {
      soundPlay(SoundFx::Error); // Mark 1.33 arm-delete warning click
      deleteArmed = true;
      deleteArmUntilMs = now + 3000;
      updateDisplay();
      return;
    }
    deleteArmed = false;

    if (!deleteProfileFromFile(path, local, &err)) {
      profileClearContentArea(TFT_BLACK);
      tft.setCursor(10, 30 + yshift);
      tft.setTextColor(UI_WARN);
      tft.print("Delete FAILED");
      tft.setCursor(10, 45 + yshift);
      tft.setTextColor(TFT_WHITE);
      tft.print(err);
      delay(1200);
      profileRestoreChrome();
      return;
    }

    refreshSdIndex(false);
    if (sdTotalProfiles == 0) currentProfileIndex = 0;
    else if (currentProfileIndex >= sdTotalProfiles) currentProfileIndex = (uint16_t)(sdTotalProfiles - 1);
    selectedValid = false;
    cacheDirty = true;
    updateDisplay();
}

void runUI() {
    #define STATUS_BAR_Y_OFFSET 20
    #define STATUS_BAR_HEIGHT 16
    #define ICON_SIZE 16
    #define ICON_NUM 4

    static int iconX[ICON_NUM] = {130, 170, 210, 10};
    static int iconY = STATUS_BAR_Y_OFFSET;

    static const unsigned char* icons[ICON_NUM] = {
        bitmap_icon_antenna,
        bitmap_icon_recycle,
        bitmap_icon_undo,
        bitmap_icon_go_back
    };

    if (!uiDrawn) {
        tft.fillRect(0, STATUS_BAR_Y_OFFSET, SCREEN_WIDTH, STATUS_BAR_HEIGHT, DARK_GRAY);

        for (int i = 0; i < ICON_NUM; i++) {
            if (icons[i] != NULL) {
                tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, UI_ICON);
            }
        }
        tft.drawFastHLine(0, 19, 240, UI_LINE);
        tft.drawFastHLine(0, STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT, 240, UI_LINE);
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
                    if (sdTotalProfiles > 0) {
                        transmitProfile(currentProfileIndex);
                    }
                    break;
                case 1:
                    if (sdTotalProfiles > 0) {
                        deleteProfile(currentProfileIndex);
                    }
                    break;
                case 2: {
                    soundPlay(SoundFx::Select); // Mark 1.33 click
                    refreshSdIndex(true);
                    selectedValid = false;
                    cacheDirty = true;
                    deleteArmed = false;
                    updateDisplay();
                    break;
                }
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
            if (y >= LIST_Y && y < (LIST_Y + (ITEMS_PER_PAGE * ROW_H)) && x >= LIST_X && x < (LIST_X + LIST_W)) {
              uint8_t row = (uint8_t)((y - LIST_Y) / ROW_H);
              uint16_t oldIdx = currentProfileIndex;
              uint16_t start = pageStartForIndex(currentProfileIndex);
              uint16_t idx = (uint16_t)(start + row);
              if (idx < sdTotalProfiles) {
                currentProfileIndex = idx;
                selectedValid = false;
                cacheDirty = true;
                deleteArmed = false;
                updateSelectionUI(oldIdx, false);
              }
            }
            if (y > STATUS_BAR_Y_OFFSET && y < STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT) {
                for (int i = 0; i < ICON_NUM; i++) {
                    if (x > iconX[i] && x < iconX[i] + ICON_SIZE) {
                        if (icons[i] != NULL && animationState == 0) {

                            if (i == 3) {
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

void saveSetup() {
    if (!rfModuleCheckOrWarn(true)) { feature_exit_requested = true; return; }
    pauseBackgroundRadioTasks(); reclaimSharedSpiBus(); // Mark 1.29
    Serial.begin(115200);
    setTouchButtonInputEnabled(true);
    subghzSetProfileNavLabels();

    ELECHOUSE_cc1101.setSpiPin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, CC1101_CS);
    // Mark 1.24: only GDO0 (GPIO8) wired; no setGDO(8,8)

    EEPROM.begin(EEPROM_SIZE);
    loadProfileCount();
    printProfiles();

#if HAS_PCF8574_BUTTONS
    pcf.pinMode(BTN_UP, INPUT_PULLUP);
    pcf.pinMode(BTN_DOWN, INPUT_PULLUP);
    pcf.pinMode(BTN_LEFT, INPUT_PULLUP);
    pcf.pinMode(BTN_RIGHT, INPUT_PULLUP);
    pcf.pinMode(BTN_SELECT, INPUT_PULLUP);
#endif

    subghzClearBody(TFT_BLACK);
    tft.setTextColor(UI_TEXT);

    setupTouchscreen();

    float currentBatteryVoltage = readBatteryVoltage();
    drawStatusBar(currentBatteryVoltage, true);
    subghzRedrawNavChrome();
    uiDrawn = false;

    ELECHOUSE_cc1101.Init();
    ELECHOUSE_cc1101.setCCMode(0);
    ELECHOUSE_cc1101.setModulation(2);
    pinMode(SUBGHZ_RX_PIN, INPUT);
    pinMode(SUBGHZ_TX_PIN, INPUT);
    ELECHOUSE_cc1101.SetRx();

    mySwitch.enableReceive(SUBGHZ_RX_PIN);
    s_profileRxArmed = true; // Mark 1.22
    mySwitch.setRepeatTransmit(8);

    refreshSdIndex(false);
    cacheDirty = true;
    deleteArmed = false;
    updateDisplay();
    uiDrawn = false;
    runUI();
    subghzRedrawNavChrome();
}

void saveLoop() {

    if (feature_active && (feature_exit_requested || featureExitButtonPressed())) {
        feature_exit_requested = true;
        return;
    }

    maintainTouchNavBar();
    runUI();
    profileHandleNavButtons();

    static unsigned long lastDebounceTime = 0;
    const unsigned long debounceDelay = 200;

    static bool prevUp = false;
    static bool prevDown = false;
    static bool prevRight = false;
    static bool prevLeft = false;
    const bool prevPressed    = isPhysicalButtonPressed(BTN_UP);
    const bool nextPressed    = isPhysicalButtonPressed(BTN_DOWN);
    const bool txPressed      = isPhysicalButtonPressed(BTN_RIGHT);
    const bool deletePressed = isPhysicalButtonPressed(BTN_LEFT);

    if (sdTotalProfiles > 0) {

        if (nextPressed && !prevDown && millis() - lastDebounceTime > debounceDelay) {
            profileSelectNext();
            lastDebounceTime = millis();
        }

        if (prevPressed && !prevUp && millis() - lastDebounceTime > debounceDelay) {
            profileSelectPrev();
            lastDebounceTime = millis();
        }

        if (txPressed && !prevRight && millis() - lastDebounceTime > debounceDelay) {
            transmitProfile(currentProfileIndex);
            lastDebounceTime = millis();
        }

        if (deletePressed && !prevLeft && millis() - lastDebounceTime > debounceDelay) {
            deleteProfile(currentProfileIndex);
            lastDebounceTime = millis();
        }
    }

    prevUp = prevPressed;
    prevDown = nextPressed;
    prevRight = txPressed;
    prevLeft = deletePressed;
}

void saveExit() {
  // Mark 1.22: disableReceive on exit (only if armed) + radio idle.
  if (s_profileRxArmed) {
    mySwitch.disableReceive();
    s_profileRxArmed = false;
  }
  ELECHOUSE_cc1101.setSidle();
  pinMode(CC1101_CS, OUTPUT);
  digitalWrite(CC1101_CS, HIGH);
  pinMode(SUBGHZ_RX_PIN, INPUT); // GPIO8 on NM-CYD-C5
  pinMode(SUBGHZ_TX_PIN, INPUT);
}

}

namespace subjammer {

void updateDisplay();

static bool uiDrawn = false;

static unsigned long lastDebounceTime = 0;
const unsigned long debounceDelay = 200;

#define SCREEN_WIDTH 240
#define SCREEN_HEIGHT 64

static constexpr uint8_t JAM_BTN_LEFT  = 4;
static constexpr uint8_t JAM_BTN_RIGHT = 5;
static constexpr uint8_t JAM_BTN_DOWN  = 3;
static constexpr uint8_t JAM_BTN_UP    = 6;

bool jammingRunning = false;
bool continuousMode = true;
bool autoMode = false;
unsigned long lastSweepTime = 0;
const unsigned long sweepInterval = 1000;

static const uint32_t subghz_frequency_list[] = {
    300000000, 303875000, 304250000, 310000000, 314000000, 315000000,
    318000000, 390000000, 418000000, 433075000, 433420000, 433920000,
    434420000, 434775000, 438900000, 868350000, 915000000, 925000000
};
const int numFrequencies = sizeof(subghz_frequency_list) / sizeof(subghz_frequency_list[0]);
int currentFrequencyIndex = 12; // Mark 1.29 434.42 (was 315: jammed wrong freq)
float targetFrequency = subghz_frequency_list[currentFrequencyIndex] / 1000000.0;

static constexpr int kJammerStatusLineY = 79;
static constexpr int kJammerYSHIFT = 20;
static constexpr int kJammerValueLineH = 11;
static constexpr int kJammerProgressY = 60 + kJammerYSHIFT;

static bool s_jammerStaticDrawn = false;

struct JammerDisplayCache {
  bool valid = false;
  int freqMHz100 = -1;
  bool autoMode = false;
  bool continuousMode = false;
  bool jammingRunning = false;
  bool grabbing = false; // Mark 1.33
  int progress = -1;
  bool blinkOn = false;
};

static JammerDisplayCache s_jammerDisp;

static void jammerInvalidateDisplay() {
  s_jammerStaticDrawn = false;
  s_jammerDisp = JammerDisplayCache{};
}

static bool s_grabbing = false;
static int s_manualFreqIdx = 12; // Mark 1.33 manual freq kept across Auto grab
static uint8_t s_grabPos = 0;
static int s_grabSweeps = 0;
static int s_grabBestIdx = -1;
static int s_grabBestRssi = -999;
// False-lock guard: a freq must exceed the threshold in at least
// 2 of the 3 sweeps to lock; one noise spike no longer jams a
// random frequency.
static uint8_t s_grabHits[18] = {0};
static int16_t s_grabPeak[18] = {0};
static void subjammerResetGrab() {
  s_grabPos = 0;
  s_grabSweeps = 0;
  s_grabBestIdx = -1;
  s_grabBestRssi = -999;
  memset(s_grabHits, 0, sizeof(s_grabHits));
  for (int i = 0; i < 18; i++) s_grabPeak[i] = -999;
}
static void subjammerApplyFrequency(); // Mark 1.29 fwd
static void subjammerStartTx() {
  // Mark 1.29 async ASK/OOK. Before: modulation 0 (2-FSK), GDO0 never
  // pinMode(OUTPUT) (digitalWrite HIGH = weak pull-up), loop hammered
  // TXFIFO+STX every iteration on shared SPI.
  holdSdInactiveOnSharedSpi();
  pinMode(SUBGHZ_TX_PIN, OUTPUT); digitalWrite(SUBGHZ_TX_PIN, LOW);
  ELECHOUSE_cc1101.setSidle();
  ELECHOUSE_cc1101.setMHZ(targetFrequency);
  ELECHOUSE_cc1101.setCCMode(0);
  ELECHOUSE_cc1101.setModulation(2); // ASK/OOK like Replay TX
  ELECHOUSE_cc1101.setPA(12);
  ELECHOUSE_cc1101.SetTx();
  digitalWrite(SUBGHZ_TX_PIN, HIGH);
}
static void subjammerStopTx() {
  digitalWrite(SUBGHZ_TX_PIN, LOW);
  ELECHOUSE_cc1101.setSidle();
}
static void subjammerToggleJam() {
  if (s_grabbing) {
    // Power during Grab: cancel the grab and restore the manual
    // freq first, so jamming starts there, not on whatever sweep
    // position the grab happened to be passing through.
    s_grabbing = false; autoMode = false;
    currentFrequencyIndex = s_manualFreqIdx;
    targetFrequency = subghz_frequency_list[currentFrequencyIndex] / 1000000.0;
    subjammerResetGrab();
  }
  jammingRunning = !jammingRunning;
  s_grabbing = false; autoMode = false; // Mark 1.33 manual live again
  soundPlay(jammingRunning ? SoundFx::Jam : SoundFx::ToggleOff);
  if (jammingRunning) { Serial.println("Jamming started"); subjammerStartTx(); }
  else { Serial.println("Jamming stopped"); subjammerStopTx(); }
  jammerInvalidateDisplay(); updateDisplay();
  lastDebounceTime = millis();
}

static void subjammerFreqNext() {
  if (autoMode) {
    return;
  }
  soundPlay(SoundFx::Move); // Mark 1.33 click
  currentFrequencyIndex = (currentFrequencyIndex + 1) % numFrequencies;
  targetFrequency = subghz_frequency_list[currentFrequencyIndex] / 1000000.0;
  subjammerApplyFrequency();
  updateDisplay();
  lastDebounceTime = millis();
}

static void subjammerFreqPrev() {
  if (autoMode) {
    return;
  }
  soundPlay(SoundFx::Move); // Mark 1.33 click
  currentFrequencyIndex = (currentFrequencyIndex - 1 + numFrequencies) % numFrequencies;
  targetFrequency = subghz_frequency_list[currentFrequencyIndex] / 1000000.0;
  subjammerApplyFrequency();
  updateDisplay();
  lastDebounceTime = millis();
}

static void subjammerApplyFrequency() {
  if (jammingRunning) subjammerStartTx();
  else { ELECHOUSE_cc1101.setSidle(); ELECHOUSE_cc1101.setMHZ(targetFrequency); digitalWrite(SUBGHZ_TX_PIN, LOW); }
}

static void subjammerAutoSweepIfDue() {
  // Mark 1.23 AUTO-GRAB: RX-sweep freq list, RSSI peak = remote freq,
  // lock it and start jamming there. Press remote while "GRAB..." shows.
  if (!s_grabbing || millis() - lastSweepTime < 90) return; // Mark 1.29 was 60
  lastSweepTime = millis();
  ELECHOUSE_cc1101.setMHZ(targetFrequency);
  ELECHOUSE_cc1101.SetRx();
  delay(12);
  int rssi = ELECHOUSE_cc1101.getRssi();
  if (currentFrequencyIndex >= 0 && currentFrequencyIndex < 18) {
    if (rssi > s_grabPeak[currentFrequencyIndex]) {
      s_grabPeak[currentFrequencyIndex] = (int16_t)rssi;
    }
    if (rssi > -75 && s_grabHits[currentFrequencyIndex] < 255) {
      s_grabHits[currentFrequencyIndex]++;
    }
  }
  { // Mark 1.29 common-first grab order
    static const uint8_t kGrabOrder[] = {12,11,10,9,13,14,5,7,15,16,8,17,3,4,6,0,1,2};
    s_grabPos++;
    if (s_grabPos >= sizeof(kGrabOrder)) { s_grabPos = 0; s_grabSweeps++; }
    if (s_grabSweeps < 3) {
      currentFrequencyIndex = kGrabOrder[s_grabPos];
      targetFrequency = subghz_frequency_list[currentFrequencyIndex] / 1000000.0;
      updateDisplay(); return;
    }
  }
  if (true) {
    s_grabbing = false; autoMode = false; // Mark 1.29 Freq+/- live again
    // Lock only a freq seen strong in >=2 of 3 sweeps (best peak
    // among those); a single-sweep spike is treated as no signal.
    s_grabBestIdx = -1; s_grabBestRssi = -999;
    for (int i = 0; i < 18; i++) {
      if (s_grabHits[i] >= 2 && s_grabPeak[i] > s_grabBestRssi) {
        s_grabBestRssi = s_grabPeak[i];
        s_grabBestIdx = i;
      }
    }
    if (s_grabBestIdx >= 0 && s_grabBestRssi > -75) {
      currentFrequencyIndex = s_grabBestIdx;
      targetFrequency = subghz_frequency_list[currentFrequencyIndex] / 1000000.0;
      jammingRunning = true;
      subjammerStartTx(); soundPlay(SoundFx::Jam); // Mark 1.29
      Serial.printf("[grab] locked %.2f MHz RSSI %d\n", targetFrequency, s_grabBestRssi);
    } else {
      currentFrequencyIndex = s_manualFreqIdx; // Mark 1.33 manual retained
      targetFrequency = subghz_frequency_list[currentFrequencyIndex] / 1000000.0;
      subjammerApplyFrequency();
      soundPlay(SoundFx::Error); // Mark 1.33 grab found nothing
      Serial.println("[grab] no strong signal, keep manual");
    }
    subjammerResetGrab();
    s_jammerDisp.freqMHz100 = -1;
    updateDisplay();
    return;
  }
}

static void subjammerToggleAuto() {
  // Mark 1.33: Auto icon/Grab actually auto-grabs (press remote now),
  // then jams on the grabbed freq. Press again while grabbing =
  // cancel back to the manual freq, untouched.
  if (s_grabbing) {
    s_grabbing = false; autoMode = false;
    currentFrequencyIndex = s_manualFreqIdx;
    targetFrequency = subghz_frequency_list[currentFrequencyIndex] / 1000000.0;
    subjammerResetGrab();
    subjammerApplyFrequency();
    soundPlay(SoundFx::ToggleOff);
    s_jammerDisp.freqMHz100 = -1;
    updateDisplay();
    lastDebounceTime = millis();
    return;
  }
  s_manualFreqIdx = currentFrequencyIndex;
  autoMode = true; s_grabbing = true;
  subjammerResetGrab(); // grabPos/hits always start clean
  soundPlay(SoundFx::ScanStart); // Mark 1.29 grab = press remote now
  jammingRunning = false;
  ELECHOUSE_cc1101.setSidle();
  currentFrequencyIndex = 12; // Mark 1.29 grab starts 434.42 common-first
  targetFrequency = subghz_frequency_list[12] / 1000000.0;
  lastSweepTime = 0;
  s_jammerDisp.freqMHz100 = -1;
  updateDisplay();
  lastDebounceTime = millis();
}

void subjammerHandleNavButtons() {
  if (!featureHasTouchNavBar()) {
    return;
  }

  if (isTouchNavButtonPressedEdge(BTN_UP)) {
    subjammerToggleJam();
    subghzWaitNavRelease(BTN_UP);
  }
  if (isTouchNavButtonPressedEdge(BTN_LEFT)) {
    subjammerFreqPrev();
    subghzWaitNavRelease(BTN_LEFT);
  }
  if (isTouchNavButtonPressedEdge(BTN_RIGHT)) {
    subjammerFreqNext();
    subghzWaitNavRelease(BTN_RIGHT);
  }
  if (isTouchNavButtonPressedEdge(BTN_DOWN)) {
    subjammerToggleAuto();
    subghzWaitNavRelease(BTN_DOWN);
  }
}

static void jammerDrawStatusSeparator() {
  tft.drawFastHLine(0, kJammerStatusLineY, 240, UI_LINE);
}

static void jammerDrawValueCell(int x, int y, int w, int h, const String& text, uint16_t color) {
  const int maxH = kJammerStatusLineY - y;
  if (maxH <= 0) {
    return;
  }
  const int clipH = min(h, maxH);
  tft.fillRect(x, y, w, clipH, TFT_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(color, FEATURE_BG);
  tft.setCursor(x, y);
  tft.print(text);
}

static void jammerDrawStaticChrome() {
  if (s_jammerStaticDrawn) {
    return;
  }

  const int bodyBottom = subghzContentBottom();
  const int bodyH = min(kJammerStatusLineY - 40, bodyBottom - 40);
  if (bodyH > 0) {
    tft.fillRect(0, 40, 240, bodyH, TFT_BLACK);
  }
  jammerDrawStatusSeparator();

  tft.setTextSize(1);
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  tft.setCursor(5, 22 + kJammerYSHIFT);
  tft.print("Freq:");
  tft.setCursor(130, 22 + kJammerYSHIFT);
  tft.print("Mode:");
  tft.setCursor(5, 42 + kJammerYSHIFT);
  tft.print("Status:");

  s_jammerStaticDrawn = true;
}

static void jammerDrawProgressBar(int progress) {
  tft.fillRect(0, kJammerProgressY, 240, 4, TFT_BLACK);
  if (progress > 0) {
    tft.fillRect(0, kJammerProgressY, progress, 4, UI_WARN);
  }
}

static void jammerDrawBlinkDot(bool on) {
  const int cx = 220;
  const int cy = 22 + kJammerYSHIFT;
  const int r = 2;
  if (on) {
    tft.fillCircle(cx, cy, r, UI_WARN);
  } else {
    tft.fillRect(cx - r, cy - r, r * 2 + 1, r * 2 + 1, TFT_BLACK);
  }
}

// Mark 1.34: advanced Jammer panel in the previously empty area
// below the status separator (approved top rows unchanged): big
// neon frequency readout, animated TX bars, touchable preset chips
// (incl. 434.42), mode + Grab chips, exact HAT switch hint.
static const uint8_t kJammerPresets[] = {0, 5, 7, 8, 11, 12, 15, 16};
static constexpr int kJammerPresetCount = 8;
static constexpr int kJammerPanelY = 84;
static int jammerChipX(int col) { return 6 + col * 58; }
static constexpr int kJammerChipW = 54;
static constexpr int kJammerChipH = 24;
static constexpr int kJammerChipRowY[2] = {154, 182};
static constexpr int kJammerActionY = 212;
static constexpr int kJammerActionH = 26;

static void jammerDrawTxBars(bool active) {
  // 5 vertical bars right of the big readout; heights cycle while
  // TX is live, flat dim when idle. Caller throttles redraws.
  static uint8_t s_phase = 0;
  s_phase++;
  const int baseY = 112;
  for (int i = 0; i < 5; i++) {
    const int x = 196 + i * 8;
    tft.fillRect(x, 88, 5, 24, TFT_BLACK);
    const int h = active ? 6 + (int)((s_phase * 7 + i * 11) % 18) : 3;
    tft.fillRect(x, baseY - h, 5, h, active ? 0xF800 : 0x01E0);
  }
}

static void jammerDrawPanel() {
  const int bottom = subghzContentBottom() - 4;
  if (bottom <= kJammerPanelY + 40) return;
  tft.fillRect(0, kJammerPanelY, 240, bottom - kJammerPanelY, TFT_BLACK);
  tft.drawRoundRect(4, kJammerPanelY, 232, bottom - kJammerPanelY, 4, UI_LINE);

  // Big frequency readout, colour = state.
  const uint16_t stateColor = jammingRunning ? 0xF800
                            : s_grabbing     ? 0xFBE4
                                             : GREEN;
  char buf[24];
  snprintf(buf, sizeof(buf), "%.2f", targetFrequency);
  tft.setTextFont(1); tft.setTextSize(3); tft.setTextColor(stateColor, FEATURE_BG);
  tft.setCursor(14, 88); tft.print(buf);
  tft.setTextSize(2); tft.setCursor(126, 96); tft.print("MHz");
  tft.setTextSize(1); tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
  tft.setCursor(14, 116);
  tft.print(s_grabbing ? "GRABBING - hold remote button"
            : jammingRunning ? (continuousMode ? "JAMMING - continuous carrier"
                                               : "JAMMING - noise")
                             : "IDLE - Toggle to start jamming");
  jammerDrawTxBars(jammingRunning);

  // Preset chips.
  tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
  tft.setCursor(6, 142); tft.print("PRESETS");
  for (int i = 0; i < kJammerPresetCount; i++) {
    const int idx = kJammerPresets[i];
    const int x = jammerChipX(i % 4);
    const int y = kJammerChipRowY[i / 4];
    const bool sel = (idx == currentFrequencyIndex) && !s_grabbing;
    tft.fillRoundRect(x, y, kJammerChipW, kJammerChipH, 4,
                      sel ? 0x01E0 : FEATURE_BG);
    tft.drawRoundRect(x, y, kJammerChipW, kJammerChipH, 4,
                      sel ? GREEN : UI_LINE);
    snprintf(buf, sizeof(buf), "%.2f",
             subghz_frequency_list[idx] / 1000000.0);
    tft.setTextSize(1);
    tft.setTextColor(sel ? GREEN : UI_TEXT, sel ? 0x01E0 : FEATURE_BG);
    tft.setCursor(x + (kJammerChipW - (int)tft.textWidth(buf)) / 2, y + 8);
    tft.print(buf);
  }

  // Mode + Grab action chips.
  const int halfW = 112;
  tft.fillRoundRect(6, kJammerActionY, halfW, kJammerActionH, 4, TFT_BLACK);
  tft.drawRoundRect(6, kJammerActionY, halfW, kJammerActionH, 4, UI_LINE);
  snprintf(buf, sizeof(buf), "MODE: %s", continuousMode ? "CONT" : "NOISE");
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  tft.setCursor(6 + (halfW - (int)tft.textWidth(buf)) / 2, kJammerActionY + 9);
  tft.print(buf);
  tft.fillRoundRect(122, kJammerActionY, halfW, kJammerActionH, 4,
                    s_grabbing ? 0x4200 : FEATURE_BG);
  tft.drawRoundRect(122, kJammerActionY, halfW, kJammerActionH, 4,
                    s_grabbing ? 0xFBE4 : GREEN);
  snprintf(buf, sizeof(buf), "%s", s_grabbing ? "GRABBING..." : "GRAB AUTO");
  tft.setTextColor(s_grabbing ? 0xFBE4 : GREEN, s_grabbing ? 0x4200 : FEATURE_BG);
  tft.setCursor(122 + (halfW - (int)tft.textWidth(buf)) / 2, kJammerActionY + 9);
  tft.print(buf);

  if (bottom > 262) {
    tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
    tft.setCursor(6, 246);
    tft.print("HAT: Switch 4 = CC1101");
    tft.setCursor(6, 258);
    tft.print("Grab auto-finds remote freq, then jams");
  }
  tft.setTextSize(1);
}

static void jammerPanelTouch(int x, int y) {
  if (y >= kJammerChipRowY[0] && y < kJammerChipRowY[1] + kJammerChipH) {
    const int row = (y >= kJammerChipRowY[1]) ? 1 : 0;
    for (int col = 0; col < 4; col++) {
      const int cx = jammerChipX(col);
      if (x >= cx && x < cx + kJammerChipW) {
        if (s_grabbing) { soundPlay(SoundFx::Error); return; }
        soundPlay(SoundFx::Move); // Mark 1.34 click
        currentFrequencyIndex = kJammerPresets[row * 4 + col];
        targetFrequency = subghz_frequency_list[currentFrequencyIndex] / 1000000.0;
        subjammerApplyFrequency();
        updateDisplay();
        lastDebounceTime = millis();
        return;
      }
    }
    return;
  }
  if (y >= kJammerActionY && y < kJammerActionY + kJammerActionH) {
    if (x >= 6 && x < 118) {
      continuousMode = !continuousMode;
      // Mark 1.34: leaving Noise mid-jam could leave GDO0 LOW, so
      // "continuous carrier" was actually silent. Restore carrier.
      if (jammingRunning && continuousMode) digitalWrite(SUBGHZ_TX_PIN, HIGH);
      soundPlay(continuousMode ? SoundFx::ToggleOn : SoundFx::ToggleOff);
      updateDisplay();
      lastDebounceTime = millis();
    } else if (x >= 122 && x < 234) {
      subjammerToggleAuto(); // Grab start/cancel, with its sounds
    }
  }
}

static void jammerPollBlinkIndicator() {
  const bool wantBlink = jammingRunning; // Mark 1.34 was autoMode&&jam (never true)
  const bool blinkOn = wantBlink && ((millis() % 1000) < 500);
  if (!s_jammerDisp.valid) {
    return;
  }
  if (blinkOn != s_jammerDisp.blinkOn) {
    jammerDrawBlinkDot(blinkOn);
    s_jammerDisp.blinkOn = blinkOn;
  }
}

void updateDisplay() {
    jammerDrawStaticChrome();

    char freqBuf[20];
    char modeBuf[8];
    char statusBuf[8];

    if (autoMode) {
      snprintf(freqBuf, sizeof(freqBuf), "Auto:%.1f", targetFrequency);
    } else {
      snprintf(freqBuf, sizeof(freqBuf), "%.2f MHz", targetFrequency);
    }
    snprintf(modeBuf, sizeof(modeBuf), "%s", continuousMode ? "Cont" : "Noise");
    snprintf(statusBuf, sizeof(statusBuf), "%s", s_grabbing ? "Grab..." : jammingRunning ? "Jamming" : "Idle   "); // Mark 1.33

    const int freqKey = (int)(targetFrequency * 100.0f + 0.5f);
    const bool fullRedraw = !s_jammerDisp.valid;
    if (fullRedraw || s_jammerDisp.freqMHz100 != freqKey ||
        s_jammerDisp.autoMode != autoMode) {
      jammerDrawValueCell(40, 22 + kJammerYSHIFT, 96, kJammerValueLineH, freqBuf,
                          autoMode ? UI_WARN : UI_TEXT);
      s_jammerDisp.freqMHz100 = freqKey;
      s_jammerDisp.autoMode = autoMode;
    }

    if (fullRedraw || s_jammerDisp.continuousMode != continuousMode) {
      jammerDrawValueCell(165, 22 + kJammerYSHIFT, 40, kJammerValueLineH, modeBuf,
                          continuousMode ? UI_WARN : UI_TEXT);
      s_jammerDisp.continuousMode = continuousMode;
    }

    if (fullRedraw || s_jammerDisp.jammingRunning != jammingRunning ||
        s_jammerDisp.grabbing != s_grabbing) { // Mark 1.33
      jammerDrawValueCell(50, 42 + kJammerYSHIFT, 72, kJammerValueLineH, statusBuf,
                          jammingRunning ? UI_WARN : UI_TEXT);
      s_jammerDisp.jammingRunning = jammingRunning;
      s_jammerDisp.grabbing = s_grabbing;
    }

    if (autoMode) {
      // Mark 1.34: progress = grab sweep position (was freq index,
      // which jumped around the common-first order meaninglessly).
      const int done = s_grabSweeps * 18 + s_grabPos;
      const int progress = done * 240 / 54;
      if (fullRedraw || s_jammerDisp.progress != progress) {
        jammerDrawProgressBar(progress);
        s_jammerDisp.progress = progress;
      }
    } else if (s_jammerDisp.progress != -1) {
      jammerDrawProgressBar(0);
      s_jammerDisp.progress = -1;
      if (s_jammerDisp.blinkOn) {
        jammerDrawBlinkDot(false);
        s_jammerDisp.blinkOn = false;
      }
    }

    jammerDrawStatusSeparator();
    // Mark 1.34: keep the advanced panel in sync on any state change.
    {
      static int s_panelFreq = -1;
      static int s_panelState = -1;
      const int state = (jammingRunning ? 4 : 0) | (s_grabbing ? 2 : 0) |
                        (continuousMode ? 1 : 0);
      // During Grab the freq hops every ~90ms; repainting the whole
      // panel per hop would lag the sweep. Top row shows the sweep
      // freq live; panel repaints on state change (grab start/end).
      if (fullRedraw || s_panelState != state ||
          (!s_grabbing && s_panelFreq != freqKey)) {
        jammerDrawPanel();
        s_panelFreq = freqKey;
        s_panelState = state;
      }
    }
    s_jammerDisp.valid = true;
}

void runUI() {
    #define SCREEN_WIDTH  240
    #define SCREENHEIGHT 320
    #define STATUS_BAR_Y_OFFSET 20
    #define STATUS_BAR_HEIGHT 16
    #define ICON_SIZE 16
    #define ICON_NUM 6

    static int iconX[ICON_NUM] = {50, 90, 130, 170, 210, 10};
    static int iconY = STATUS_BAR_Y_OFFSET;

    static const unsigned char* icons[ICON_NUM] = {
        bitmap_icon_power,
        bitmap_icon_antenna,
        bitmap_icon_random,
        bitmap_icon_sort_down_minus,
        bitmap_icon_sort_up_plus,
        bitmap_icon_go_back
    };

    if (!uiDrawn) {
        tft.fillRect(0, STATUS_BAR_Y_OFFSET, SCREEN_WIDTH, STATUS_BAR_HEIGHT, DARK_GRAY);

        for (int i = 0; i < ICON_NUM; i++) {
            if (icons[i] != NULL) {
                tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, UI_ICON);
            }
        }
        tft.drawFastHLine(0, 19, 240, UI_LINE);
        tft.drawFastHLine(0, STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT, 240, UI_LINE);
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
                    subjammerToggleJam(); // Mark 1.29 one TX path
                    break;
                case 1:
                 continuousMode = !continuousMode;
                  if (jammingRunning && continuousMode) digitalWrite(SUBGHZ_TX_PIN, HIGH); // Mark 1.34 carrier restore
                  soundPlay(continuousMode ? SoundFx::ToggleOn : SoundFx::ToggleOff); // Mark 1.33 click
                  Serial.print("Jamming mode: ");
                  Serial.println(continuousMode ? "Continuous Carrier" : "Noise");
                  updateDisplay();
                  lastDebounceTime = millis();
                    break;
                case 2:
                  subjammerToggleAuto(); // Mark 1.33 Auto icon = auto-grab then jam (was dead)
                    break;
                case 3:
                  subjammerFreqPrev(); // Mark 1.33 guarded in Auto + click
                    break;
                 case 4:
                  subjammerFreqNext(); // Mark 1.33 guarded in Auto + click
                    break;
                case 5:
                    feature_exit_requested = true;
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
        static bool s_panelDown = false; // Mark 1.34 press-edge latch
        if (feature_active && readTouchXY(x, y)) {
            if (y > kJammerPanelY && !s_panelDown) {
                s_panelDown = true;
                jammerPanelTouch(x, y);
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
        } else {
            s_panelDown = false;
        }
        lastTouchCheck = millis();
    }
#undef SCREEN_WIDTH
#undef SCREENHEIGHT
#undef STATUS_BAR_Y_OFFSET
#undef STATUS_BAR_HEIGHT
#undef ICON_SIZE
#undef ICON_NUM
}

void subjammerSetup() {
  if (!rfModuleCheckOrWarn(true)) { feature_exit_requested = true; return; } // Mark 1.21: absent module -> exit, no Init hang
    jammingRunning = false; autoMode = false; s_grabbing = false; // Mark 1.29
    s_manualFreqIdx = currentFrequencyIndex;
    subjammerResetGrab();
    pauseBackgroundRadioTasks(); // Mark 1.29 was missing: bg scan fought jammer
    reclaimSharedSpiBus(); holdSdInactiveOnSharedSpi();
    setTouchButtonInputEnabled(true);
    subghzSetJammerNavLabels();
    subghzClearBody(TFT_BLACK);
    drawStatusBar(readBatteryVoltage(), true);
    subghzRedrawNavChrome();

    ELECHOUSE_cc1101.setSpiPin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, CC1101_CS);

    ELECHOUSE_cc1101.Init();
    ELECHOUSE_cc1101.setCCMode(0);
    ELECHOUSE_cc1101.setModulation(2); // Mark 1.29 ASK/OOK (was 2-FSK)
    ELECHOUSE_cc1101.setRxBW(500.0);
    ELECHOUSE_cc1101.setPA(12);
    ELECHOUSE_cc1101.setMHZ(targetFrequency);
    ELECHOUSE_cc1101.setSidle();
    pinMode(SUBGHZ_TX_PIN, OUTPUT); digitalWrite(SUBGHZ_TX_PIN, LOW); // Mark 1.29

    randomSeed(esp_random()); // Mark 1.22

#if HAS_PCF8574_BUTTONS
    pcf.pinMode(BTN_LEFT, INPUT_PULLUP);
    pcf.pinMode(BTN_RIGHT, INPUT_PULLUP);
    pcf.pinMode(BTN_DOWN, INPUT_PULLUP);
    pcf.pinMode(BTN_UP, INPUT_PULLUP);
#endif
    delay(100);

    subghzClearBody(TFT_BLACK);
    drawStatusBar(readBatteryVoltage(), true);

    setupTouchscreen();

   jammerInvalidateDisplay();
   updateDisplay();
   uiDrawn = false;
   subghzRedrawNavChrome();
}

void subjammerLoop() {

    if (feature_active && (feature_exit_requested || featureExitButtonPressed())) {
        // Mark 1.34: stop TX right here, not only in Exit() -- the
        // carrier must die the moment Exit is tapped.
        if (jammingRunning || s_grabbing) {
          jammingRunning = false; s_grabbing = false; autoMode = false;
          subjammerStopTx();
        }
        feature_exit_requested = true;
        return;
    }
    { // Mark 1.34 animated TX bars while jamming (throttled)
      static uint32_t s_txAnimMs = 0;
      if (jammingRunning && millis() - s_txAnimMs >= 140) {
        s_txAnimMs = millis();
        jammerDrawTxBars(true);
      }
    }

    maintainTouchNavBar();
    runUI();
    if (uiDrawn) {
      tft.drawFastHLine(0, 19, 240, UI_LINE);
      tft.drawFastHLine(0, 36, 240, UI_LINE);
      if (s_jammerDisp.valid) {
        jammerDrawStatusSeparator();
      }
    }
    jammerPollBlinkIndicator();
    subjammerHandleNavButtons();

#if HAS_PCF8574_BUTTONS
    int btnLeftState = pcf.digitalRead(JAM_BTN_LEFT);
    int btnRightState = pcf.digitalRead(JAM_BTN_RIGHT);
    int btnUpState = pcf.digitalRead(JAM_BTN_UP);
    int btnDownState = pcf.digitalRead(JAM_BTN_DOWN);
#else
    int btnLeftState = isPhysicalButtonPressed(BTN_LEFT) ? LOW : HIGH;
    int btnRightState = isPhysicalButtonPressed(BTN_RIGHT) ? LOW : HIGH;
    int btnUpState = isPhysicalButtonPressed(BTN_UP) ? LOW : HIGH;
    int btnDownState = isPhysicalButtonPressed(BTN_DOWN) ? LOW : HIGH;
#endif

    { // Mark 1.29 edge-trigger: holding Toggle re-toggled 5x/s before
      static int pU=HIGH,pR=HIGH,pL=HIGH,pD=HIGH;
      if (btnUpState==LOW && pU==HIGH) subjammerToggleJam();
      if (btnRightState==LOW && pR==HIGH && !autoMode) subjammerFreqNext();
      if (btnLeftState==LOW && pL==HIGH && !autoMode) subjammerFreqPrev();
      if (btnDownState==LOW && pD==HIGH) subjammerToggleAuto();
      pU=btnUpState; pR=btnRightState; pL=btnLeftState; pD=btnDownState;
    }

    subjammerAutoSweepIfDue();

    if (jammingRunning && !continuousMode) {
        // Mark 1.29 noise: toggle GDO0, zero SPI. Before SetTx+TXFIFO+STX
        // hammered shared SPI every loop, no yield -> UI/touch freeze.
        static uint32_t s_nextToggle = 0; static bool s_level = true;
        if ((int32_t)(millis() - s_nextToggle) >= 0) {
          s_level = !s_level;
          digitalWrite(SUBGHZ_TX_PIN, s_level ? HIGH : LOW);
          s_nextToggle = millis() + 1 + (esp_random() % 4);
        }
    }
    delay(5); // Mark 1.29 yield while jamming
  }

void subjammerExit() {
  if (s_grabbing) {
    // Exit mid-Grab: manual freq is restored, not lost to the
    // sweep position.
    currentFrequencyIndex = s_manualFreqIdx;
    targetFrequency = subghz_frequency_list[currentFrequencyIndex] / 1000000.0;
  }
  jammingRunning = false; s_grabbing = false; autoMode = false;
  subjammerResetGrab();
  digitalWrite(SUBGHZ_TX_PIN, LOW);
  ELECHOUSE_cc1101.setSidle();
  pinMode(CC1101_CS, OUTPUT);
  digitalWrite(CC1101_CS, HIGH);
  pinMode(SUBGHZ_TX_PIN, INPUT); // GPIO8 on NM-CYD-C5
}

}

namespace SubBrute {

static constexpr uint8_t BRUTE_TX_PIN = SUBGHZ_TX_PIN;

static const uint32_t kBruteFreqList[] = {
    300000000, 303875000, 304250000, 310000000, 314000000, 315000000,
    318000000, 390000000, 418000000, 433075000, 433420000, 433920000,
    434420000, 434775000, 438900000, 868350000, 915000000, 925000000
};
static constexpr int kBruteFreqCount =
    (int)(sizeof(kBruteFreqList) / sizeof(kBruteFreqList[0]));

static const uint8_t kBitsChoices[] = {8, 10, 12, 16, 18, 20, 24};
static constexpr int kBitsChoiceCount =
    (int)(sizeof(kBitsChoices) / sizeof(kBitsChoices[0]));

static const uint16_t kPulseChoicesUs[] = {250, 350, 400, 500};
static constexpr int kPulseChoiceCount =
    (int)(sizeof(kPulseChoicesUs) / sizeof(kPulseChoicesUs[0]));

static constexpr int kBarBottom = 36;
static constexpr int kPanelTop = 44;
static constexpr int kBoxHeaderH = 14;
static constexpr int kLineH = 14;
static constexpr int kPanelPadX = 4;
static constexpr int kPanelW = 240 - (kPanelPadX * 2);
static constexpr int kLabelX = 12;
static constexpr int kValueX = 58;
static constexpr int kValueW = 170;
static constexpr int kSettingsRows = 5; // Mark 1.31 Pulse row always visible
static constexpr int kSettingsInnerH = kBoxHeaderH + (kSettingsRows * kLineH) + 4;
static constexpr int kProgressInnerH = kBoxHeaderH + (kLineH * 2) + 16;
static constexpr int kRadius = 3;

enum FocusRow : uint8_t { FOCUS_FREQ = 0, FOCUS_BITS, FOCUS_MODE, FOCUS_PULSE, FOCUS_OPT, FOCUS_COUNT };
enum RunMode : uint8_t { MODE_DEBRUIJN = 0, MODE_BRUTE = 1 };
enum RunState : uint8_t { ST_IDLE = 0, ST_RUNNING, ST_DONE, ST_STOPPED };

static RCSwitch s_switch;
static bool s_uiDrawn = false;
static unsigned long s_lastDebounce = 0;
static constexpr unsigned long kDebounceMs = 200;

static int s_freqIndex = 12;  // Mark 1.31 default 434.42 (Nabin's remote); persists across entries
static int s_bitsIndex = 2;   // 12-bit
static int s_pulseIndex = 1;  // 350 us
static int s_protocol = 1;
static FocusRow s_focus = FOCUS_FREQ;
static RunMode s_mode = MODE_DEBRUIJN;
static RunState s_runState = ST_IDLE;
static bool s_stopRequested = false;
static bool s_running = false;

static uint32_t s_progressDone = 0;
// Mark 1.31 checkpoint/resume (same session): stopped run resumes
// where it left off if settings unchanged.
static uint32_t s_checkpoint = 0;
static uint32_t s_checkpointState = 1;
static uint32_t s_checkpointFirstBits = 0; // Mark 1.33 wrap bits survive stop/resume
static bool s_checkpointValid = false;
static uint32_t s_runStartMs = 0;
static uint32_t s_runStartDone = 0;
static void bruteSetNavLabels() {
  setTouchNavLabels("Prev", "Sel", "Exit", s_running ? "Stop" : "Go", "Next");
  redrawTouchButtonBar();
}
static uint32_t s_progressTotal = 0;
static uint32_t s_lastUiProgress = 0xFFFFFFFFu;
static uint8_t s_lastUiPct = 255;
static RunState s_lastUiState = ST_IDLE;
static FocusRow s_lastUiFocus = FOCUS_COUNT;
static RunMode s_lastUiMode = MODE_BRUTE;
static int s_lastUiFreq = -1;
static int s_lastUiBits = -1;
static int s_lastUiPulse = -1;
static int s_lastUiProto = -1;
static bool s_chromeDrawn = false;

static float bruteFreqMHz() {
  return kBruteFreqList[s_freqIndex % kBruteFreqCount] / 1000000.0f;
}

static uint8_t bruteBits() {
  return kBitsChoices[s_bitsIndex % kBitsChoiceCount];
}

static uint16_t brutePulseUs() {
  return kPulseChoicesUs[s_pulseIndex % kPulseChoiceCount];
}

static int settingsPanelY() { return kPanelTop; }
static int settingsPanelH() { return kSettingsInnerH; }
static int progressPanelY() { return kPanelTop + kSettingsInnerH + 6; }
static int progressPanelH() { return kProgressInnerH; }
static int hintY0() { return progressPanelY() + kProgressInnerH + 6; }

static int rowTextY(int row) {
  return settingsPanelY() + kBoxHeaderH + 2 + row * kLineH;
}

// Fibonacci LFSR feedback: taps are 1-indexed from LSB.
static uint32_t bruteLfsrFeedback(uint8_t n, uint32_t state) {
  uint32_t fb = 0;
  switch (n) {
    case 8:
      fb ^= (state >> (8 - 1)) & 1u;
      fb ^= (state >> (6 - 1)) & 1u;
      fb ^= (state >> (5 - 1)) & 1u;
      fb ^= (state >> (4 - 1)) & 1u;
      break;
    case 10:
      fb ^= (state >> (10 - 1)) & 1u;
      fb ^= (state >> (7 - 1)) & 1u;
      break;
    case 12:
      fb ^= (state >> (12 - 1)) & 1u;
      fb ^= (state >> (11 - 1)) & 1u;
      fb ^= (state >> (8 - 1)) & 1u;
      fb ^= (state >> (6 - 1)) & 1u;
      break;
    case 16:
      fb ^= (state >> (16 - 1)) & 1u;
      fb ^= (state >> (14 - 1)) & 1u;
      fb ^= (state >> (13 - 1)) & 1u;
      fb ^= (state >> (11 - 1)) & 1u;
      break;
    case 18:
      fb ^= (state >> (18 - 1)) & 1u;
      fb ^= (state >> (11 - 1)) & 1u;
      break;
    case 20:
      fb ^= (state >> (20 - 1)) & 1u;
      fb ^= (state >> (17 - 1)) & 1u;
      break;
    case 24:
      fb ^= (state >> (24 - 1)) & 1u;
      fb ^= (state >> (23 - 1)) & 1u;
      fb ^= (state >> (22 - 1)) & 1u;
      fb ^= (state >> (17 - 1)) & 1u;
      break;
    default:
      fb = (state >> (n - 1)) & 1u;
      break;
  }
  (void)n;
  return fb & 1u;
}

static void bruteRadioIdle() {
  ELECHOUSE_cc1101.setSidle();
  digitalWrite(BRUTE_TX_PIN, LOW);
}

static void brutePrepareTx() {
  holdSdInactiveOnSharedSpi();
  reclaimSharedSpiBus();
#if defined(SD_CS)
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
#endif
#if defined(CC1101_CS)
  pinMode(CC1101_CS, OUTPUT);
  digitalWrite(CC1101_CS, HIGH);
#endif
  ELECHOUSE_cc1101.setSpiPin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, CC1101_CS);
  // Mark 1.24: only GDO0 (GPIO8) wired; no setGDO(8,8)
  ELECHOUSE_cc1101.setSidle();
  ELECHOUSE_cc1101.setMHZ(bruteFreqMHz());
  ELECHOUSE_cc1101.setCCMode(0);
  ELECHOUSE_cc1101.setModulation(2);
  ELECHOUSE_cc1101.setPA(12);
  pinMode(BRUTE_TX_PIN, OUTPUT);
  digitalWrite(BRUTE_TX_PIN, LOW);
  ELECHOUSE_cc1101.SetTx();
}

static void bruteFinishTx() {
  s_switch.disableTransmit();
  // Mark 1.23: never disableReceive unarmed RCSwitch (crash)
  bruteRadioIdle();
  pinMode(BRUTE_TX_PIN, OUTPUT);
  digitalWrite(BRUTE_TX_PIN, LOW);
}

static bool bruteShouldAbort() {
  if (feature_exit_requested || featureExitButtonPressed()) {
    feature_exit_requested = true;
    s_stopRequested = true;
    return true;
  }
  if (s_stopRequested) {
    return true;
  }
  maintainTouchNavBar();
  if (isTouchNavButtonPressedEdge(BTN_UP)) {
    s_stopRequested = true;
    return true;
  }
  static bool prevPhysUp = false;
  const bool physUp = isPhysicalButtonPressed(BTN_UP);
  if (physUp && !prevPhysUp) {
    prevPhysUp = physUp;
    s_stopRequested = true;
    return true;
  }
  prevPhysUp = physUp;

  int x, y;
  if (readTouchXY(x, y)) {
    if (y > 20 && y < kBarBottom && x >= 10 && x < 26) {
      feature_exit_requested = true;
      s_stopRequested = true;
      return true;
    }
  }
  return false;
}

static void bruteWaitGoRelease() {
  const uint32_t t0 = millis();
  while ((isTouchNavButtonPressed(BTN_UP) || isPhysicalButtonPressed(BTN_UP)) &&
         (millis() - t0) < 800) {
    delay(5);
  }
  delay(30);
  (void)isTouchNavButtonPressedEdge(BTN_UP);
}

static void drawPanelFrame(int y, int h, const char* title) {
  tft.drawRoundRect(kPanelPadX, y, kPanelW, h, kRadius, UI_LINE);
  tft.setTextSize(1);
  tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
  tft.setCursor(kLabelX, y + 3);
  tft.print(title);
}

static void clearValueCell(int y) {
  tft.fillRect(kValueX, y, kValueW, kLineH - 1, TFT_BLACK);
}

static void drawSettingRow(int row, bool focused) {
  const int y = rowTextY(row);
  tft.fillRect(kLabelX, y, kValueX - kLabelX - 2, kLineH - 1, TFT_BLACK);
  clearValueCell(y);

  const char* label = "?";
  char value[28];
  value[0] = '\0';

  switch (row) {
    case FOCUS_FREQ:
      label = "Freq";
      snprintf(value, sizeof(value), "%.2f MHz", bruteFreqMHz());
      break;
    case FOCUS_BITS:
      label = "Bits";
      snprintf(value, sizeof(value), "%u", (unsigned)bruteBits());
      break;
    case FOCUS_MODE:
      label = "Mode";
      snprintf(value, sizeof(value), "%s",
               s_mode == MODE_DEBRUIJN ? "De Bruijn (raw stream)" : "Brute (framed)");
      break;
    case FOCUS_PULSE: // Mark 1.31 visible in both modes (was hidden in Brute)
      label = "Pulse";
      snprintf(value, sizeof(value), "%u us", (unsigned)brutePulseUs());
      break;
    case FOCUS_OPT:
      label = "Proto";
      snprintf(value, sizeof(value), "%d", s_protocol);
      break;
    default:
      break;
  }

  tft.setTextSize(1);
  tft.setTextColor(focused ? GREEN : UI_DIM_TEXT, FEATURE_BG);
  tft.setCursor(kLabelX, y);
  tft.print(focused ? ">" : " ");
  tft.print(label);

  tft.setTextColor(focused ? GREEN : UI_TEXT, FEATURE_BG);
  tft.setCursor(kValueX, y);
  tft.print(value);
}

static void drawProgressBody(bool force) {
  const int py = progressPanelY();
  const int statusY = py + kBoxHeaderH + 2;
  const int countY = statusY + kLineH;
  const int barX = kLabelX;
  const int barW = kPanelW - 16;
  const int barH = 6;

  uint8_t pct = 0;
  if (s_progressTotal > 0) {
    pct = (uint8_t)((s_progressDone * 100UL) / s_progressTotal);
    if (pct > 100) pct = 100;
  }

  const bool stateChanged = force || s_lastUiState != s_runState;
  const bool progChanged =
      force || s_lastUiProgress != s_progressDone || s_lastUiPct != pct;

  if (stateChanged) {
    tft.fillRect(kLabelX, statusY, kPanelW - 16, kLineH - 1, TFT_BLACK);
    tft.setTextSize(1);
    const char* st = "Idle";
    uint16_t col = UI_DIM_TEXT;
    if (s_runState == ST_RUNNING) {
      st = "Running";
      col = GREEN;
    } else if (s_runState == ST_DONE) {
      st = "Done";
      col = UI_TEXT;
    } else if (s_runState == ST_STOPPED) {
      st = "Stopped";
      col = UI_WARN;
    }
    tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
    tft.setCursor(kLabelX, statusY);
    tft.print("Status");
    tft.setTextColor(col, FEATURE_BG);
    tft.setCursor(kValueX, statusY);
    tft.print(st);
    s_lastUiState = s_runState;
  }

  if (progChanged) {
    tft.fillRect(kLabelX, countY, kPanelW - 16, kLineH - 1, TFT_BLACK);
    char buf[40];
    if (s_progressTotal == 0) {
      snprintf(buf, sizeof(buf), "0 / 0");
    } else if (s_progressTotal >= 1000000UL) {
      snprintf(buf, sizeof(buf), "%lu/%lu %u%%",
               (unsigned long)s_progressDone,
               (unsigned long)s_progressTotal,
               (unsigned)pct);
    } else {
      snprintf(buf, sizeof(buf), "%lu / %lu  %u%%",
               (unsigned long)s_progressDone,
               (unsigned long)s_progressTotal,
               (unsigned)pct);
    }
    // Mark 1.31 ETA from measured rate this run
    if (s_runState == ST_RUNNING && s_progressTotal > s_progressDone &&
        s_progressDone > s_runStartDone && millis() > s_runStartMs) {
      const uint32_t elapsed = millis() - s_runStartMs;
      const uint32_t doneRun = s_progressDone - s_runStartDone;
      const uint64_t etaMs = (uint64_t)elapsed * (s_progressTotal - s_progressDone) / doneRun;
      char eta[24];
      if (etaMs >= 86400000ULL) snprintf(eta, sizeof(eta), " ETA %llud", (unsigned long long)(etaMs / 86400000ULL));
      else if (etaMs >= 3600000ULL) snprintf(eta, sizeof(eta), " ETA %lluh", (unsigned long long)(etaMs / 3600000ULL));
      else if (etaMs >= 60000ULL) snprintf(eta, sizeof(eta), " ETA %llum", (unsigned long long)(etaMs / 60000ULL));
      else snprintf(eta, sizeof(eta), " ETA %llus", (unsigned long long)(etaMs / 1000ULL));
      strncat(buf, eta, sizeof(buf) - strlen(buf) - 1);
    }
    tft.setTextSize(1);
    tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
    tft.setCursor(kLabelX, countY);
    tft.print("Count");
    tft.setTextColor(UI_TEXT, FEATURE_BG);
    tft.setCursor(kValueX, countY);
    tft.print(buf);

    const int barY2 = countY + kLineH + 2;
    tft.fillRect(barX, barY2, barW, barH, DARK_GRAY);
    const int fill = (s_progressTotal > 0)
                         ? (int)((s_progressDone * (uint32_t)barW) / s_progressTotal)
                         : 0;
    if (fill > 0) {
      tft.fillRect(barX, barY2, min(fill, barW), barH, 0xFBE4); // Mark 1.31 upstream
    }
    s_lastUiProgress = s_progressDone;
    s_lastUiPct = pct;
  }
}

static void drawHints() {
  const int y0 = hintY0();
  const int bottom = subghzContentBottom();
  if (y0 + 20 >= bottom) {
    return;
  }
  tft.fillRect(0, y0, 240, min(28, bottom - y0), TFT_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
  tft.setCursor(kLabelX, y0);
  tft.print("Sel focus   Prev/Next adjust");
  if (y0 + 12 < bottom) {
    tft.setCursor(kLabelX, y0 + 12);
    // Mark 1.31 honest framing + long-run warning + resume hint
    if (s_mode == MODE_BRUTE && bruteBits() >= 16)
      tft.print("WARN: 16+ bit framed = very long");
    else if (s_checkpointValid && !s_running)
      tft.print("Go resumes from checkpoint");
    else if (s_mode == MODE_DEBRUIJN)
      tft.print("Raw stream, no receiver framing");
    else
      tft.print("Go start / Stop while running");
  }
}

static void updateDisplay(bool force = false) {
  if (force || !s_chromeDrawn) {
    const int bodyBottom = subghzContentBottom();
    if (bodyBottom > kBarBottom) {
      tft.fillRect(0, kBarBottom + 1, 240, bodyBottom - kBarBottom - 1, TFT_BLACK);
    }
    tft.drawFastHLine(0, 19, 240, UI_LINE);
    tft.drawFastHLine(0, kBarBottom, 240, UI_LINE);

    drawPanelFrame(settingsPanelY(), settingsPanelH(), "Settings");
    drawPanelFrame(progressPanelY(), progressPanelH(), "Progress");
    drawHints();

    for (int r = 0; r < kSettingsRows; r++) {
      drawSettingRow(r, (FocusRow)r == s_focus);
    }
    s_lastUiFocus = s_focus;
    s_lastUiMode = s_mode;
    s_lastUiFreq = s_freqIndex;
    s_lastUiBits = s_bitsIndex;
    s_lastUiPulse = s_pulseIndex;
    s_lastUiProto = s_protocol;
    s_lastUiState = (RunState)255;
    s_lastUiProgress = 0xFFFFFFFFu;
    s_lastUiPct = 255;
    s_chromeDrawn = true;
    drawProgressBody(true);
    return;
  }

  const bool settingsDirty =
      s_lastUiFocus != s_focus || s_lastUiMode != s_mode ||
      s_lastUiFreq != s_freqIndex || s_lastUiBits != s_bitsIndex ||
      s_lastUiPulse != s_pulseIndex || s_lastUiProto != s_protocol;

  if (settingsDirty) {
    for (int r = 0; r < kSettingsRows; r++) {
      drawSettingRow(r, (FocusRow)r == s_focus);
    }
    s_lastUiFocus = s_focus;
    s_lastUiMode = s_mode;
    s_lastUiFreq = s_freqIndex;
    s_lastUiBits = s_bitsIndex;
    s_lastUiPulse = s_pulseIndex;
    s_lastUiProto = s_protocol;
    drawHints();
  }

  drawProgressBody(false);
}

static void invalidateChrome() {
  s_chromeDrawn = false;
}

static void adjustFocused(int dir) {
  if (s_running) {
    return;
  }
  switch (s_focus) {
    case FOCUS_FREQ:
      s_freqIndex = (s_freqIndex + dir + kBruteFreqCount) % kBruteFreqCount;
      ELECHOUSE_cc1101.setMHZ(bruteFreqMHz());
      break;
    case FOCUS_BITS:
      s_bitsIndex = (s_bitsIndex + dir + kBitsChoiceCount) % kBitsChoiceCount;
      break;
    case FOCUS_MODE:
      s_mode = (s_mode == MODE_DEBRUIJN) ? MODE_BRUTE : MODE_DEBRUIJN;
      break;
    case FOCUS_PULSE:
      s_pulseIndex = (s_pulseIndex + dir + kPulseChoiceCount) % kPulseChoiceCount;
      break;
    case FOCUS_OPT:
      s_protocol += dir;
      if (s_protocol < 1) s_protocol = 12;
      if (s_protocol > 12) s_protocol = 1;
      break;
    default:
      break;
  }
  s_checkpointValid = false; // settings changed: checkpoint stale
  soundPlay(SoundFx::Move); // Mark 1.33 click
  updateDisplay();
  s_lastDebounce = millis();
}

static void cycleFocus() {
  if (s_running) {
    return;
  }
  s_focus = (FocusRow)((s_focus + 1) % FOCUS_COUNT);
  soundPlay(SoundFx::Key); // Mark 1.33 click
  updateDisplay();
  s_lastDebounce = millis();
}

static void focusRowAtY(int y) {
  if (s_running) {
    return;
  }
  for (int r = 0; r < kSettingsRows; r++) {
    const int ry = rowTextY(r);
    if (y >= ry && y < ry + kLineH) {
      s_focus = (FocusRow)r;
      soundPlay(SoundFx::Key); // Mark 1.33 click
      updateDisplay();
      s_lastDebounce = millis();
      return;
    }
  }
}

static void runDeBruijnStream() {
  const uint8_t n = bruteBits();
  const uint16_t pulse = brutePulseUs();
  const uint32_t mask = (1UL << n) - 1UL;
  const uint32_t total = (1UL << n) - 1UL; // non-zero codes in stream

  const uint32_t startIdx = s_checkpointValid ? s_checkpoint : 0;
  s_progressTotal = total;
  s_progressDone = startIdx;
  s_runState = ST_RUNNING;
  s_runStartMs = millis(); s_runStartDone = startIdx;
  updateDisplay(true);
  bruteSetNavLabels(); // Go -> Stop

  brutePrepareTx();
  // Deadline timing: each bit ends at an absolute deadline, so
  // loop/LFSR overhead no longer stretches every bit period.
  // If we fall behind (abort poll, UI draw), resync instead of
  // bursting catch-up bits.
  uint32_t deadlineUs = micros();
  auto waitUntilDeadline = [&]() {
    const int32_t remain = (int32_t)(deadlineUs - micros());
    if (remain > 0) {
      if (remain > 1000) delayMicroseconds(1000);
      const int32_t left = (int32_t)(deadlineUs - micros());
      if (left > 0) delayMicroseconds((uint16_t)left);
    } else {
      deadlineUs = micros(); // behind: resync, no catch-up burst
    }
  };
  auto sendBit = [&](int bit) {
    digitalWrite(BRUTE_TX_PIN, bit ? HIGH : LOW);
    deadlineUs += pulse;
    waitUntilDeadline();
  };
  auto sendGap = [&]() { // sync gap so receivers can frame
    digitalWrite(BRUTE_TX_PIN, LOW);
    deadlineUs += (uint32_t)pulse * 31;
    while ((int32_t)(deadlineUs - micros()) > 1000) delayMicroseconds(1000);
    waitUntilDeadline();
  };
  auto sendZeroCodeFramed = [&]() { // zero code is not in LFSR stream
    sendGap();
    for (int i = 0; i < n; i++) sendBit(0);
    sendGap();
  };

  // Mark 1.31: preamble + framed zero code at start (was: raw stream
  // only, zero code never sent, no sync for the receiver).
  if (startIdx == 0) {
    for (int i = 0; i < 16; i++) sendBit(i & 1); // preamble
    sendZeroCodeFramed();
  }

  uint32_t state = s_checkpointValid ? s_checkpointState : 1u;
  uint32_t firstBits = s_checkpointValid ? s_checkpointFirstBits : 0; // Mark 1.33 first n-1 stream bits, appended at end (was zeroed on resume)
  uint32_t lastUiMs = millis();
  uint32_t i = startIdx;
  for (; i < total; i++) {
    if ((i & 0x7Fu) == 0) { // abort poll every 128 bits (~45ms)
      if (bruteShouldAbort()) break;
      const uint32_t now = millis();
      if (now - lastUiMs >= 1000) { // UI still <=1Hz
        lastUiMs = now;
        s_progressDone = i;
        drawProgressBody(false);
        maintainTouchNavBar();
        yield();
      }
      deadlineUs = micros(); // poll/UI stretched this bit; resync
    }
    const uint8_t bit = (uint8_t)(state & 1u);
    if (i < (uint32_t)(n - 1)) firstBits |= ((uint32_t)bit << i);
    sendBit(bit);
    const uint32_t fb = bruteLfsrFeedback(n, state);
    state = ((state << 1) | fb) & mask;
  }

  const bool stopped = s_stopRequested || feature_exit_requested;
  if (!stopped) {
    // Append first n-1 bits so the last codes wrap-complete, then
    // framed zero code at end.
    for (int b = 0; b < n - 1; b++) sendBit((firstBits >> b) & 1u);
    sendZeroCodeFramed();
    s_checkpointValid = false; s_checkpointFirstBits = 0;
    s_progressDone = total;
    s_runState = ST_DONE;
  } else {
    s_checkpoint = i; s_checkpointState = state;
    s_checkpointFirstBits = firstBits; // Mark 1.33 resume appends true wrap bits
    s_checkpointValid = true;
    s_progressDone = i;
    s_runState = ST_STOPPED;
  }
  digitalWrite(BRUTE_TX_PIN, LOW);
  bruteFinishTx();
  soundPlay(stopped ? SoundFx::Back : SoundFx::Success); // Mark 1.33
  s_running = false;
  s_stopRequested = false;
  bruteSetNavLabels(); // Stop -> Go
  updateDisplay(true);
}

static void runBruteForce() {
  const uint8_t bits = bruteBits();
  // Practical cap: framed RCSwitch brute beyond 12 bits is extremely slow.
  // Still allow larger sizes, but keep the loop responsive.
  const uint32_t total = (bits >= 31) ? 0x7FFFFFFFu : (1UL << bits);

  const uint32_t startCode = s_checkpointValid ? s_checkpoint : 0;
  s_progressTotal = total;
  s_progressDone = startCode;
  s_runState = ST_RUNNING;
  s_runStartMs = millis(); s_runStartDone = startCode;
  updateDisplay(true);
  bruteSetNavLabels(); // Go -> Stop

  brutePrepareTx();
  s_switch.enableTransmit(BRUTE_TX_PIN);
  s_switch.setProtocol(s_protocol);
  s_switch.setPulseLength(brutePulseUs());
  // Mark 1.31: repeat 2 (was 1: most receivers need >=2 identical
  // frames to accept; doubles per-code time, ETA shows it).
  s_switch.setRepeatTransmit(2);

  uint32_t lastUiMs = millis();
  uint32_t code = startCode;
  for (; code < total; code++) {
    // Poll stop often — send() itself blocks briefly per code.
    if ((code & 0x03u) == 0) {
      if (bruteShouldAbort()) {
        s_progressDone = code;
        break;
      }
      yield();
    }

    s_switch.send(code, bits);
    s_progressDone = code + 1;

    // Keep progress alive so the UI doesn't look hung.
    const uint32_t now = millis();
    if (now - lastUiMs >= 250) { // Mark 1.31 progress 4Hz
#if defined(CC1101_CS)
      digitalWrite(CC1101_CS, HIGH);
#endif
      drawProgressBody(false);
      maintainTouchNavBar();
      // TFT SPI can disturb CC1101 — re-enter TX for the next burst.
      ELECHOUSE_cc1101.SetTx();
      lastUiMs = now;
      yield();
    }
  }

  bruteFinishTx();
  soundPlay((s_stopRequested || feature_exit_requested) ? SoundFx::Back : SoundFx::Success); // Mark 1.33

  if (s_stopRequested || feature_exit_requested) {
    s_checkpoint = code; s_checkpointValid = true; // resume same session
    s_runState = ST_STOPPED;
  } else {
    s_checkpointValid = false;
    s_progressDone = total;
    s_runState = ST_DONE;
  }
  s_running = false;
  s_stopRequested = false;
  bruteSetNavLabels();
  updateDisplay(true);
}

static void startOrStop() {
  if (s_running) { s_stopRequested = true; return; } // Mark 1.23 no nested run
  if (false) {
    s_stopRequested = true;
    s_lastDebounce = millis();
    return;
  }

  bruteWaitGoRelease();
  soundPlay(SoundFx::ScanStart); // Mark 1.33 Go click
  s_stopRequested = false;
  s_running = true;
  s_runState = ST_RUNNING;
  s_progressDone = 0;
  s_progressTotal = 0;
  updateDisplay(true);

  if (s_mode == MODE_DEBRUIJN) {
    runDeBruijnStream();
  } else {
    runBruteForce();
  }
  s_lastDebounce = millis();
}

void bruteHandleNavButtons() {
  if (!featureHasTouchNavBar()) {
    return;
  }
  if (isTouchNavButtonPressedEdge(BTN_LEFT)) {
    adjustFocused(-1);
    subghzWaitNavRelease(BTN_LEFT);
  }
  if (isTouchNavButtonPressedEdge(BTN_RIGHT)) {
    adjustFocused(+1);
    subghzWaitNavRelease(BTN_RIGHT);
  }
  if (isTouchNavButtonPressedEdge(BTN_DOWN)) {
    cycleFocus();
    subghzWaitNavRelease(BTN_DOWN);
  }
  if (isTouchNavButtonPressedEdge(BTN_UP)) {
    startOrStop();
    subghzWaitNavRelease(BTN_UP);
  }
}

void runUI() {
  // Avoid jammer/replay macros (SCREEN_WIDTH, ICON_NUM, …) leaking into this scope.
  static constexpr int kBarY = 20;
  static constexpr int kBarH = 16;
  static constexpr int kIconSz = 16;
  static constexpr int kIconN = 6;
  static constexpr int kScreenW = 240;

  static int iconX[kIconN] = {50, 90, 130, 170, 210, 10};
  static int iconY = kBarY;

  static const unsigned char* icons[kIconN] = {
      bitmap_icon_power,
      bitmap_icon_antenna,
      bitmap_icon_random,
      bitmap_icon_sort_down_minus,
      bitmap_icon_sort_up_plus,
      bitmap_icon_go_back
  };

  if (!s_uiDrawn) {
    tft.fillRect(0, kBarY, kScreenW, kBarH, DARK_GRAY);
    for (int i = 0; i < kIconN; i++) {
      if (icons[i] != NULL) {
        tft.drawBitmap(iconX[i], iconY, icons[i], kIconSz, kIconSz, UI_ICON);
      }
    }
    tft.drawFastHLine(0, 19, 240, UI_LINE);
    tft.drawFastHLine(0, kBarY + kBarH, 240, UI_LINE);
    s_uiDrawn = true;
  }

  static unsigned long lastAnimationTime = 0;
  static int animationState = 0;
  static int activeIcon = -1;

  if (animationState > 0 && millis() - lastAnimationTime >= 150) {
    if (animationState == 1) {
      tft.drawBitmap(iconX[activeIcon], iconY, icons[activeIcon], kIconSz, kIconSz, UI_ICON);
      animationState = 2;
      switch (activeIcon) {
        case 0:
          startOrStop();
          break;
        case 1:
          if (!s_running) {
            s_mode = (s_mode == MODE_DEBRUIJN) ? MODE_BRUTE : MODE_DEBRUIJN;
            s_checkpointValid = false; // Mark 1.33 checkpoint is per-mode
            soundPlay(SoundFx::ToggleOn); // Mark 1.33 click
            updateDisplay();
          }
          break;
        case 2:
          cycleFocus();
          break;
        case 3:
          adjustFocused(-1);
          break;
        case 4:
          adjustFocused(+1);
          break;
        case 5:
          feature_exit_requested = true;
          s_stopRequested = true;
          break;
      }
    } else if (animationState == 2) {
      animationState = 0;
      activeIcon = -1;
    }
    lastAnimationTime = millis();
  }

  static unsigned long lastTouchCheck = 0;
  if (millis() - lastTouchCheck >= 50) {
    int x, y;
    if (feature_active && readTouchXY(x, y)) {
      if (y > kBarY && y < kBarY + kBarH) {
        for (int i = 0; i < kIconN; i++) {
          if (x > iconX[i] && x < iconX[i] + kIconSz) {
            if (icons[i] != NULL && animationState == 0) {
              if (i == 5) {
                feature_exit_requested = true;
                s_stopRequested = true;
              } else {
                tft.drawBitmap(iconX[i], iconY, icons[i], kIconSz, kIconSz, TFT_BLACK);
                animationState = 1;
                activeIcon = i;
                lastAnimationTime = millis();
              }
            }
            break;
          }
        }
      } else if (!s_running && y >= settingsPanelY() &&
                 y < settingsPanelY() + settingsPanelH()) {
        focusRowAtY(y);
      }
    }
    lastTouchCheck = millis();
  }
}

void subBruteSetup() {
  pauseBackgroundRadioTasks(); // Mark 1.31 pause BEFORE module probe
  if (!rfModuleCheckOrWarn(true)) { feature_exit_requested = true; return; }
  Serial.begin(115200);
  setTouchButtonInputEnabled(true);
  subghzSetBruteNavLabels();
  subghzClearBody(TFT_BLACK);
  drawStatusBar(readBatteryVoltage(), true);
  subghzRedrawNavChrome();

  holdSdInactiveOnSharedSpi();
  reclaimSharedSpiBus();

#if defined(SD_CS)
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
#endif
#if defined(CC1101_CS)
  pinMode(CC1101_CS, OUTPUT);
  digitalWrite(CC1101_CS, HIGH);
#endif

  ELECHOUSE_cc1101.setSpiPin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, CC1101_CS);
  // Mark 1.24: only GDO0 (GPIO8) wired; no setGDO(8,8)
  ELECHOUSE_cc1101.Init();
  ELECHOUSE_cc1101.setCCMode(0);
  ELECHOUSE_cc1101.setModulation(2);
  ELECHOUSE_cc1101.setRxBW(500.0);
  ELECHOUSE_cc1101.setPA(12);
  ELECHOUSE_cc1101.setMHZ(bruteFreqMHz());
  ELECHOUSE_cc1101.setSidle();
  pinMode(BRUTE_TX_PIN, INPUT);

  // Mark 1.31: settings persist across entries (was reset every
  // time: 434.42/24/350/proto1 had to be re-dialled). Checkpoint
  // progress also kept for resume.
  s_running = false;
  s_stopRequested = false;
  if (!s_checkpointValid) {
    s_runState = ST_IDLE;
    s_progressDone = 0;
    s_progressTotal = 0;
  } else {
    s_runState = ST_STOPPED;
  }

#if HAS_PCF8574_BUTTONS
  pcf.pinMode(BTN_LEFT, INPUT_PULLUP);
  pcf.pinMode(BTN_RIGHT, INPUT_PULLUP);
  pcf.pinMode(BTN_DOWN, INPUT_PULLUP);
  pcf.pinMode(BTN_UP, INPUT_PULLUP);
#endif
  delay(100);

  subghzClearBody(TFT_BLACK);
  drawStatusBar(readBatteryVoltage(), true);
  setupTouchscreen();

  invalidateChrome();
  s_uiDrawn = false;
  updateDisplay(true);
  subghzRedrawNavChrome();
}

void subBruteLoop() {
  if (feature_active && (feature_exit_requested || featureExitButtonPressed())) {
    feature_exit_requested = true;
    s_stopRequested = true;
    return;
  }

  maintainTouchNavBar();
  runUI();
  if (s_uiDrawn) {
    tft.drawFastHLine(0, 19, 240, UI_LINE);
    tft.drawFastHLine(0, kBarBottom, 240, UI_LINE);
  }
  bruteHandleNavButtons();

#if HAS_PCF8574_BUTTONS
  const int btnLeftState = pcf.digitalRead(BTN_LEFT);
  const int btnRightState = pcf.digitalRead(BTN_RIGHT);
  const int btnUpState = pcf.digitalRead(BTN_UP);
  const int btnDownState = pcf.digitalRead(BTN_DOWN);
#else
  const int btnLeftState = isPhysicalButtonPressed(BTN_LEFT) ? LOW : HIGH;
  const int btnRightState = isPhysicalButtonPressed(BTN_RIGHT) ? LOW : HIGH;
  const int btnUpState = isPhysicalButtonPressed(BTN_UP) ? LOW : HIGH;
  const int btnDownState = isPhysicalButtonPressed(BTN_DOWN) ? LOW : HIGH;
#endif

  if (btnLeftState == LOW && millis() - s_lastDebounce > kDebounceMs) {
    adjustFocused(-1);
  }
  if (btnRightState == LOW && millis() - s_lastDebounce > kDebounceMs) {
    adjustFocused(+1);
  }
  if (btnDownState == LOW && millis() - s_lastDebounce > kDebounceMs) {
    cycleFocus();
  }
  if (btnUpState == LOW && millis() - s_lastDebounce > kDebounceMs) {
    startOrStop();
  }
}

void subBruteExit() {
  // Mark 1.31 exit cleanup (dispatcher-called, idempotent)
  s_stopRequested = true;
  s_running = false;
  ELECHOUSE_cc1101.setSidle();
  pinMode(BRUTE_TX_PIN, INPUT); // GDO0/GPIO8 release
#if defined(CC1101_CS)
  pinMode(CC1101_CS, INPUT_PULLUP); // CS9 release
#endif
}

}  // namespace SubBrute

namespace jammingdetector {

static constexpr uint16_t JD_SAMPLES = MORTALDIV_JD_RSSI_SAMPLES;
static constexpr double JD_SAMPLE_HZ = 5000.0;
static constexpr double JD_RXBW = 650.0;
// Mark 1.34 false-positive root causes (fixed below): the old logic
// used ONE fixed frequency, an absolute -75 dBm busy threshold at
// 650 kHz RX bandwidth, and a noise floor that only adapted when
// duty was already low -- so if ambient RSSI sat above -75 on entry
// (normal in a busy 433 band / wide RXBW), duty pinned at 100%, the
// floor never learned, and "JAMMING DETECTED" fired within 400 ms
// with nothing jamming. There was also no settle time after tune,
// so AGC/RSSI-register transients counted as signal.
// New logic: auto-scan every common SubGHz frequency, calibrate a
// per-frequency baseline on entry, and only declare jamming for a
// SUSTAINED strong signal well above that baseline (or an extremely
// strong absolute signal), verified continuously on one frequency.
static constexpr float JD_REL_MARGIN_DB = 12.0f;   // mean above baseline
static constexpr int JD_CANDIDATE_MIN_DBM = -78;   // absolute floor, candidate
static constexpr int JD_JAM_MIN_DBM = -75;         // absolute floor, verified
static constexpr int JD_ABS_STRONG_DBM = -58;      // jammer-on-at-entry override
static constexpr float JD_CANDIDATE_DUTY = 0.65f;
static constexpr float JD_JAM_DUTY = 0.80f;
static constexpr float JD_ABS_STRONG_DUTY = 0.90f;
static constexpr uint32_t JD_VERIFY_MS = 1200;     // sustained before DETECTED
static constexpr uint32_t JD_CLEAR_MS = 800;       // sustained quiet to clear
// A candidate that stays "strong" but never sustains verifyStrong
// (e.g. duty 0.65-0.79, or verify bursts broken by strong-only
// windows resetting the verify clock) used to lock AUTO scan on
// that frequency forever and block baseline adaptation there.
// Bound the lock: unverified after ~4 s, drop the candidate, let
// AUTO scan resume from the next frequency, and cool that
// frequency down so it is sampled (and its baseline can adapt)
// without immediately re-locking. An absolute-strong signal
// still re-arms instantly during cooldown.
static constexpr uint32_t JD_CANDIDATE_TIMEOUT_MS = 4000;
static constexpr uint32_t JD_CANDIDATE_COOLDOWN_MS = 4000;
static constexpr int JD_SETTLE_MS = 14;            // AGC settle after tune

// All common SubGHz remotes/jammers within CC1101 bands
// (300-348 / 387-464 / 779-928 MHz).
static const uint32_t kFreqHz[] = {
    300000000UL, 303875000UL, 304250000UL, 310000000UL, 314000000UL,
    315000000UL, 318000000UL, 345000000UL, 390000000UL, 418000000UL,
    433075000UL, 433420000UL, 433920000UL, 434420000UL, 434775000UL,
    438900000UL, 868350000UL, 915000000UL, 925000000UL};
static constexpr uint8_t kFreqCount = sizeof(kFreqHz) / sizeof(kFreqHz[0]);
// Common-first scan order (434.42 / 433.92 / 315 first).
static const uint8_t kScanOrder[] = {13, 12, 11, 10, 14, 15, 5, 8, 16, 17,
                                     9, 18, 3, 4, 6, 7, 0, 1, 2};
static uint8_t freqIdx = 13; // 434.42
static uint8_t scanPos = 0;
static bool autoScan = true;        // Freq-/+ locks manual, Auto resumes
static bool baselineReady = false;  // entry calibration sweep done
static uint8_t calibPos = 0;
static float baselineDbm[kFreqCount];
static bool candidate = false;      // strong signal, verifying sustain
static uint32_t candidateSinceMs = 0;       // candidate lock start (timeout)
static uint32_t candidateVerifySinceMs = 0; // continuous verifyStrong start
static uint32_t candidateCooldownUntilMs[kFreqCount] = {};
// Manual Freq-/+ pressed during the entry calibration sweep: the
// sweep retunes every window, so the choice is remembered here
// and applied the moment calibration finishes (was: silently
// lost, landing on the last calibration frequency instead).
static int8_t pendingManualFreqIdx = -1;
static uint32_t jamClearSinceMs = 0;
static float lastDuty = 0.0f;
static int lastMeanDbm = -100;
static bool lastActivity = false;

static unsigned int samplingPeriod = 0;

static bool jamActive = false;
static uint32_t jamStartMs = 0;
static int jamPeakDbm = -127;
static uint32_t eventCount = 0;

static bool logEnabled = false;
static bool logMounted = false;
static bool prevLeft = false, prevRight = false, prevUp = false, prevDown = false;

static constexpr int kJdBarBottom = 36;
static constexpr int kJdSectionGap = 6;
static constexpr int kJdPad = 4;
static constexpr int kJdPanelW = 240 - (kJdPad * 2);
static constexpr int kJdRadius = 3;
static constexpr int kJdLabelX = 10;
static constexpr int kJdCol2LabelX = 128;
static constexpr int kJdValueX = 44;
static constexpr int kJdCol2ValueX = 162;
static constexpr int kJdCol1ValueW = 78;
static constexpr int kJdCol2ValueW = 70;
static constexpr int kJdLineH = 12;
static constexpr int kJdPanelHeader = 14;
static constexpr int kJdInfoY = kJdBarBottom + 4;
static constexpr int kJdInfoH = 46;
static constexpr int kJdInfoRow1Y = kJdInfoY + kJdPanelHeader + 2;
static constexpr int kJdInfoRow2Y = kJdInfoRow1Y + kJdLineH + 2;
static constexpr int kJdStatusY = kJdInfoY + kJdInfoH + kJdSectionGap;
static constexpr int kJdStatusH = 30;
static constexpr int kJdWaveY = kJdStatusY + kJdStatusH + kJdSectionGap;
static constexpr int kJdWaveHeader = 14;

static constexpr int kWaveW = MORTALDIV_JD_WAVE_WIDTH;
static constexpr int kWaveRssiMin = -100;
static constexpr int kWaveRssiMax = -35;
static int8_t waveBuf[kWaveW];
static uint16_t waveWrite = 0;
static float waveSmooth = -95.0f;

static bool s_chromeDrawn = false;
static bool s_jdUiDrawn = false;
static bool s_waveHasPrev = false;
static int16_t s_wavePrevY[kWaveW];
static uint8_t s_statusState = 255;

struct JdDisp {
  bool valid = false;
  uint8_t freqIdx = 255;
  bool autoScan = false;
  int rssi = -999;
  int floor = -999;
  int dutyPct = -1;
  uint32_t events = 0xFFFFFFFFu;
  bool logOn = false;
};
static JdDisp s_disp;

// Single place that drops a candidate, so the lock-start and
// verify clocks can never go stale across the many clear sites
// (timeout, burst end, jam end, manual move, reset, entry).
static void jdClearCandidate() {
  candidate = false;
  candidateSinceMs = 0;
  candidateVerifySinceMs = 0;
}

static void cc1101BeginRx() {
  ELECHOUSE_cc1101.setSpiPin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, CC1101_CS);
  ELECHOUSE_cc1101.Init();
  ELECHOUSE_cc1101.setModulation(2);
  ELECHOUSE_cc1101.setRxBW(JD_RXBW);
  // Mark 1.24: only GDO0 (GPIO8) wired; no setGDO(8,8)
  ELECHOUSE_cc1101.setMHZ(kFreqHz[freqIdx] / 1000000.0);
  ELECHOUSE_cc1101.SetRx();
}

static void tuneTo(uint8_t idx) {
  freqIdx = idx % kFreqCount;
  ELECHOUSE_cc1101.setSidle();
  ELECHOUSE_cc1101.setMHZ(kFreqHz[freqIdx] / 1000000.0);
  ELECHOUSE_cc1101.SetRx();
  // Mark 1.34: let AGC/RSSI settle before any sample counts --
  // unsettled reads were part of the entry false positive.
  delay(JD_SETTLE_MS);
  s_disp.freqIdx = 255;
}

// Manual Freq-/+ (touch icons and physical/nav buttons share
// this). After calibration: lock manual on the stepped frequency
// immediately. During calibration the sweep owns the tuner, so
// only remember the choice (repeat presses step from the
// remembered choice, not from wherever the sweep currently is);
// Loop() applies it as soon as calibration completes, and the
// readout keeps showing AUTO/SCANNING until then. A frequency
// the user explicitly picks also leaves candidate cooldown, so
// it is evaluated fresh.
static void jdManualFreqStep(int dir) {
  jdClearCandidate();
  jamActive = false;
  jamClearSinceMs = 0;
  soundPlay(SoundFx::Move);
  if (!baselineReady) {
    const int base = (pendingManualFreqIdx >= 0) ? pendingManualFreqIdx
                                                 : (int)freqIdx;
    pendingManualFreqIdx =
        (int8_t)((base + dir + kFreqCount) % kFreqCount);
    candidateCooldownUntilMs[pendingManualFreqIdx] = 0;
    return;
  }
  autoScan = false; // manual lock
  pendingManualFreqIdx = -1;
  tuneTo((uint8_t)(freqIdx + dir + kFreqCount));
  candidateCooldownUntilMs[freqIdx] = 0;
  s_disp.freqIdx = 255;
}

static bool jdMountSD() {
  if (logMounted && SD.exists("/")) return true;

#if defined(CC1101_CS)
  pinMode(CC1101_CS, OUTPUT);
  digitalWrite(CC1101_CS, HIGH);
#endif

  restoreSdAfterSharedSpi();
  logMounted = isSDCardAvailable();
  return logMounted;
}

static void logEvent(uint32_t whenMs, uint32_t durMs, int peakDbm, int dutyPct) {
  if (!logEnabled) return;

  restoreSdAfterSharedSpi();
  if (jdMountSD()) {
    if (!SD.exists(LOG_DIR)) SD.mkdir(LOG_DIR);
    File f = SD.open(LOG_DIR "/jamdet.csv", FILE_APPEND);
    if (f) {
      f.printf("%lu,%.2f,JAM,%d,%lu,%d\n",
               (unsigned long)whenMs, kFreqHz[freqIdx] / 1000000.0, peakDbm,
               (unsigned long)durMs, dutyPct);
      f.close();
    }
  }
  cc1101BeginRx();
}

static int jdWaveBottom() {
  return subghzContentBottom() - 2;
}

static int jdPlotTop() {
  return kJdWaveY + kJdWaveHeader + 4;
}

static int jdPlotHeight() {
  const int h = jdWaveBottom() - jdPlotTop() - 2;
  return h > 8 ? h : 8;
}

static int jdRssiToY(int dbm) {
  dbm = constrain(dbm, kWaveRssiMin, kWaveRssiMax);
  const int plotH = jdPlotHeight();
  return jdPlotTop() + plotH - 2 -
         ((dbm - kWaveRssiMin) * (plotH - 4) / (kWaveRssiMax - kWaveRssiMin));
}

static void jdDrawValueCell(int x, int y, int w, const char* text, uint16_t color) {
  tft.fillRect(x, y, w, kJdLineH, TFT_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(color, FEATURE_BG);
  tft.setCursor(x, y);
  tft.print(text);
}

static void jdInvalidateContent() {
  s_chromeDrawn = false;
  s_statusState = 255;
  s_disp.valid = false;
  s_waveHasPrev = false;
  waveWrite = 0;
  waveSmooth = -95.0f;
  memset(waveBuf, kWaveRssiMin, sizeof(waveBuf));
}

static void jdInvalidateAll() {
  jdInvalidateContent();
  s_jdUiDrawn = false;
}

static void jdResetStats() {
  // Mark 1.34: Reset/Auto = back to auto-scan with a fresh baseline
  // calibration sweep (status shows SCANNING, never a false DETECTED).
  eventCount = 0;
  jamActive = false;
  jdClearCandidate();
  for (uint8_t i = 0; i < kFreqCount; i++) candidateCooldownUntilMs[i] = 0;
  pendingManualFreqIdx = -1; // Auto/Reset cancels a queued manual freq
  jamClearSinceMs = 0;
  autoScan = true;
  baselineReady = false;
  calibPos = 0;
  scanPos = 0;
  lastActivity = false;
  jdInvalidateContent();
}

static void jdRunUI() {
  static constexpr int kBarY = 20;
  static constexpr int kBarH = 16;
  static constexpr int kIconSz = 16;
  static constexpr int kIconN = 5;
  static constexpr int kBackIdx = 4;

  static int iconX[kIconN] = {90, 130, 170, 210, 10};
  static int iconY = kBarY;

  static const unsigned char* icons[kIconN] = {
      bitmap_icon_sort_down_minus,
      bitmap_icon_floppy,
      bitmap_icon_undo,
      bitmap_icon_sort_up_plus,
      bitmap_icon_go_back,
  };

  if (!s_jdUiDrawn) {
    tft.fillRect(0, kBarY, 240, kBarH, DARK_GRAY);
    for (int i = 0; i < kIconN; i++) {
      tft.drawBitmap(iconX[i], iconY, icons[i], kIconSz, kIconSz, UI_ICON);
    }
    tft.drawFastHLine(0, 19, 240, UI_LINE);
    tft.drawFastHLine(0, kBarY + kBarH, 240, UI_LINE);
    s_jdUiDrawn = true;
  }

  static unsigned long lastAnimationTime = 0;
  static int animationState = 0;
  static int activeIcon = -1;

  if (animationState > 0 && millis() - lastAnimationTime >= 150) {
    if (animationState == 1) {
      if (activeIcon >= 0 && activeIcon != kBackIdx) {
        tft.drawBitmap(iconX[activeIcon], iconY, icons[activeIcon], kIconSz, kIconSz, UI_ICON);
      }
      animationState = 2;
      switch (activeIcon) {
        case 0:
          jdManualFreqStep(-1); // manual lock (queued if calibrating)
          break;
        case 1:
          logEnabled = !logEnabled;
          s_disp.logOn = !logEnabled;
          break;
        case 2:
          jdResetStats();
          break;
        case 3:
          jdManualFreqStep(+1); // manual lock (queued if calibrating)
          break;
        case kBackIdx:
          feature_exit_requested = true;
          break;
        default:
          break;
      }
    } else if (animationState == 2) {
      animationState = 0;
      activeIcon = -1;
    }
    lastAnimationTime = millis();
  }

  static unsigned long lastTouchCheck = 0;
  if (millis() - lastTouchCheck >= 50) {
    int x, y;
    if (feature_active && readTouchXY(x, y)) {
      if (y > kBarY && y < kBarY + kBarH) {
        for (int i = 0; i < kIconN; i++) {
          if (x > iconX[i] && x < iconX[i] + kIconSz) {
            if (animationState == 0) {
              if (i == kBackIdx) {
                feature_exit_requested = true;
              } else {
                tft.fillRect(iconX[i], iconY, kIconSz, kIconSz, DARK_GRAY);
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

static void jdDrawPanelFrame(int y, int h, const char* title) {
  tft.drawRoundRect(kJdPad, y, kJdPanelW, h, kJdRadius, UI_LINE);
  tft.setTextSize(1);
  tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
  tft.setCursor(kJdLabelX, y + 3);
  tft.print(title);
}

static void jdDrawPlotGridLines() {
  const int plotX = kJdPad + 4;
  const int plotW = kJdPanelW - 8;
  const int plotTop = jdPlotTop();
  const int plotH = jdPlotHeight();
  if (plotH < 8) {
    return;
  }

  for (int g = 1; g < 4; g++) {
    const int gy = plotTop + (plotH * g) / 4;
    tft.drawFastHLine(plotX + 1, gy, plotW - 2, 0x4208); // Mark 1.31 upstream grid
  }
  for (int g = 1; g < 4; g++) {
    const int gx = plotX + (plotW * g) / 4;
    tft.drawFastVLine(gx, plotTop + 1, plotH - 2, 0x4208);
  }
}

static void jdDrawPlotBackground() {
  const int plotX = kJdPad + 4;
  const int plotW = kJdPanelW - 8;
  const int plotTop = jdPlotTop();
  const int plotH = jdPlotHeight();
  if (plotH < 8) {
    return;
  }

  tft.fillRect(plotX, plotTop, plotW, plotH, TFT_BLACK);
  jdDrawPlotGridLines();
}

static void jdDrawStaticChrome() {
  if (s_chromeDrawn) {
    return;
  }

  const int bodyBottom = jdWaveBottom();
  tft.fillRect(0, kJdBarBottom + 1, 240, bodyBottom - kJdBarBottom - 1, TFT_BLACK);

  jdDrawPanelFrame(kJdInfoY, kJdInfoH, "Monitor");
  tft.setTextSize(1);
  tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
  tft.setCursor(kJdLabelX, kJdInfoRow1Y);
  tft.print("Freq");
  tft.setCursor(kJdLabelX, kJdInfoRow2Y);
  tft.print("RSSI");
  tft.setCursor(kJdCol2LabelX, kJdInfoRow1Y);
  tft.print("Duty");
  tft.setCursor(kJdCol2LabelX, kJdInfoRow2Y);
  tft.print("Log");

  const int waveH = bodyBottom - kJdWaveY;
  if (waveH > kJdWaveHeader + 12) {
    jdDrawPanelFrame(kJdWaveY, waveH, "Signal");
    jdDrawPlotBackground();
  }

  s_chromeDrawn = true;
  s_disp.valid = false;
  s_statusState = 255;
}

// state: 0 CLEAR, 1 ACTIVITY, 2 JAMMING DETECTED, 3 SCANNING (calibrating)
static void jdDrawStatusBox(uint8_t st) {
  if (st == s_statusState && s_disp.valid) {
    return;
  }
  s_statusState = st;

  // Mark 1.31 functional colours hardcoded (theme was washing them out)
  uint16_t bg = (st == 2) ? 0xF800 : (st == 1) ? 0xFBE4
              : (st == 3) ? 0x01E0 : 0x07E0;
  uint16_t fg = (st == 3) ? GREEN : TFT_BLACK;
  // Mark 1.34: sound only on real events (was Radar ping on CLEAR).
  if (st == 2 || st == 1) {
    static uint32_t s_jdSndMs = 0;
    if (millis() - s_jdSndMs > 1200) {
      s_jdSndMs = millis();
      soundPlay(st == 2 ? SoundFx::Jam : SoundFx::Detect);
    }
  }
  const char* s = (st == 2) ? "JAMMING DETECTED"
                : (st == 1) ? "ACTIVITY"
                : (st == 3) ? "SCANNING..." : "CLEAR";

  tft.fillRoundRect(kJdPad, kJdStatusY, kJdPanelW, kJdStatusH, kJdRadius, bg);
  tft.drawRoundRect(kJdPad, kJdStatusY, kJdPanelW, kJdStatusH, kJdRadius, UI_LINE);
  tft.setTextColor(fg, bg);
  uint8_t sz = 2;
  tft.setTextSize(sz);
  if (tft.textWidth(s) > kJdPanelW - 8) { sz = 1; tft.setTextSize(sz); }
  const int16_t tw = tft.textWidth(s);
  const int16_t th = 8 * sz;
  tft.setCursor(kJdPad + (kJdPanelW - tw) / 2, kJdStatusY + (kJdStatusH - th) / 2);
  tft.print(s);
  tft.setTextSize(1);
}

static void jdUpdateInfo(int rssiNow, int dutyPct) {
  jdDrawStaticChrome();

  const bool full = !s_disp.valid;
  char buf[28];

  if (full || s_disp.freqIdx != freqIdx || s_disp.autoScan != autoScan) {
    // Mark 1.34 honest readout: AUTO + freq actually being sampled,
    // or the manually locked frequency.
    if (autoScan) {
      snprintf(buf, sizeof(buf), "AUTO %.2f", kFreqHz[freqIdx] / 1000000.0);
    } else {
      snprintf(buf, sizeof(buf), "%.2f MHz", kFreqHz[freqIdx] / 1000000.0);
    }
    jdDrawValueCell(kJdValueX, kJdInfoRow1Y, kJdCol1ValueW, buf,
                    autoScan ? GREEN : UI_TEXT);
    s_disp.freqIdx = freqIdx;
    s_disp.autoScan = autoScan;
  }

  if (full || abs(s_disp.rssi - rssiNow) >= 2 ||
      abs(s_disp.floor - (int)baselineDbm[freqIdx]) >= 2) {
    // mean RSSI / calibrated baseline for this frequency
    snprintf(buf, sizeof(buf), "%d/%d dBm", rssiNow, (int)baselineDbm[freqIdx]);
    jdDrawValueCell(kJdValueX, kJdInfoRow2Y, kJdCol1ValueW, buf, UI_TEXT);
    s_disp.rssi = rssiNow;
    s_disp.floor = (int)baselineDbm[freqIdx];
  }

  if (full || abs(s_disp.dutyPct - dutyPct) >= 5 || s_disp.events != eventCount) {
    snprintf(buf, sizeof(buf), "%d%% E:%lu", dutyPct, (unsigned long)eventCount);
    jdDrawValueCell(kJdCol2ValueX, kJdInfoRow1Y, kJdCol2ValueW, buf, UI_TEXT);
    s_disp.dutyPct = dutyPct;
    s_disp.events = eventCount;
  }

  if (full || s_disp.logOn != logEnabled) {
    jdDrawValueCell(kJdCol2ValueX, kJdInfoRow2Y, kJdCol2ValueW,
                    logEnabled ? "on" : "off", logEnabled ? UI_OK : UI_DIM_TEXT);
    s_disp.logOn = logEnabled;
  }

  s_disp.valid = true;
}

static void jdDrawWaveform(uint8_t st) {
  const int plotX = kJdPad + 4;
  const int plotW = kJdPanelW - 8;
  if (jdPlotHeight() < 8 || plotW < 2 || kWaveW < 2) {
    return;
  }

  const uint16_t waveColor = (st == 2) ? 0xF800 : (st == 1) ? 0xFBE4 : 0x07E0; // Mark 1.31

  if (s_waveHasPrev) {
    for (int x = 0; x < plotW - 1; x++) {
      const int px0 = (x * (kWaveW - 1)) / (plotW - 1);
      const int px1 = ((x + 1) * (kWaveW - 1)) / (plotW - 1);
      tft.drawLine(plotX + x, s_wavePrevY[px0], plotX + x + 1, s_wavePrevY[px1], TFT_BLACK);
    }
  }

  for (int i = 0; i < kWaveW; i++) {
    s_wavePrevY[i] = jdRssiToY(waveBuf[(waveWrite + i) % kWaveW]);
  }

  for (int x = 0; x < plotW - 1; x++) {
    const int i0 = (x * (kWaveW - 1)) / (plotW - 1);
    const int i1 = ((x + 1) * (kWaveW - 1)) / (plotW - 1);
    tft.drawLine(plotX + x, s_wavePrevY[i0], plotX + x + 1, s_wavePrevY[i1], waveColor);
  }

  s_waveHasPrev = true;
  jdDrawPlotGridLines();
}

struct WindowStat { int peakDbm; int meanDbm; float duty; uint32_t elapsedMs; };

static WindowStat sampleWindow() {
  // Busy threshold follows this frequency's calibrated baseline
  // (before calibration it is only a placeholder; duty is ignored).
  int busyThresh = (int)(baselineDbm[freqIdx] + 10.0f);
  if (busyThresh < -88) busyThresh = -88;
  if (busyThresh > -65) busyThresh = -65;
  int peak = -127;
  long sum = 0;
  uint16_t busy = 0;
  const float kEwmaAlpha = 0.35f;

  const uint32_t t0 = millis();
  uint32_t micro_s = micros();
  for (int i = 0; i < JD_SAMPLES; i++) {
    const int dbm = ELECHOUSE_cc1101.getRssi();
    if (dbm > peak) peak = dbm;
    sum += dbm;
    if (dbm > busyThresh) busy++;

    waveSmooth = (kEwmaAlpha * dbm) + ((1.0f - kEwmaAlpha) * waveSmooth);
    if ((i & 1) == 0) {
      waveBuf[waveWrite] = (int8_t)constrain((int)lroundf(waveSmooth), kWaveRssiMin, kWaveRssiMax);
      waveWrite = (waveWrite + 1) % kWaveW;
    }

    while (micros() < micro_s + samplingPeriod) {}
    micro_s += samplingPeriod;
    if ((i & 31) == 31) yield(); // Mark 1.34 keep touch/sound alive
  }

  WindowStat st;
  st.peakDbm = peak;
  st.meanDbm = (int)(sum / JD_SAMPLES);
  st.duty = (float)busy / JD_SAMPLES;
  st.elapsedMs = millis() - t0;
  return st;
}

// Mark 1.34 detection state machine. Returns status state
// (0 CLEAR / 1 ACTIVITY / 2 JAMMING DETECTED). A remote burst or
// ambient noise can reach ACTIVITY, but DETECTED requires a strong
// signal sustained continuously for JD_VERIFY_MS on one frequency:
// OOK remotes have gaps (duty well under 0.80) and ambient noise is
// near baseline, so neither can false-positive. A jammer already
// running at entry is caught by the absolute-strong override even
// though calibration saw it (baseline is also capped near the
// quietest frequency, so one loud band cannot raise its own bar).
static uint8_t evaluate(const WindowStat& st) {
  lastDuty = st.duty;
  lastMeanDbm = st.meanDbm;
  const float base = baselineDbm[freqIdx];
  const uint32_t now = millis();

  const bool absStrong = st.meanDbm > JD_ABS_STRONG_DBM &&
                         st.duty >= JD_ABS_STRONG_DUTY;
  const bool strong = absStrong ||
      (st.meanDbm > base + JD_REL_MARGIN_DB &&
       st.meanDbm > JD_CANDIDATE_MIN_DBM && st.duty >= JD_CANDIDATE_DUTY);
  const bool verifyStrong = absStrong ||
      (st.meanDbm > base + JD_REL_MARGIN_DB &&
       st.meanDbm > JD_JAM_MIN_DBM && st.duty >= JD_JAM_DUTY);

  if (jamActive) {
    if (st.peakDbm > jamPeakDbm) jamPeakDbm = st.peakDbm;
    if (verifyStrong) {
      jamClearSinceMs = 0;
    } else {
      if (jamClearSinceMs == 0) jamClearSinceMs = now;
      if (now - jamClearSinceMs >= JD_CLEAR_MS) {
        jamActive = false;
        jdClearCandidate();
        jamClearSinceMs = 0;
        logEvent(jamStartMs, now - jamStartMs, jamPeakDbm,
                 (int)(lastDuty * 100.0f));
        soundPlay(SoundFx::Success); // jam ended
      }
    }
  } else if (candidate) {
    if (candidateSinceMs != 0 &&
        now - candidateSinceMs >= JD_CANDIDATE_TIMEOUT_MS) {
      // Strong for ~4 s without ever sustaining verifyStrong for
      // JD_VERIFY_MS: not verified jamming. Drop the lock so AUTO
      // scan resumes on the next Loop() hop (scanPos already
      // points here, so scanning continues with the next
      // frequency) and cool this frequency down; during cooldown
      // it is still sampled on each scan pass and its baseline
      // may adapt below, but it cannot re-lock unless the signal
      // turns absolute-strong.
      jdClearCandidate();
      candidateCooldownUntilMs[freqIdx] = now + JD_CANDIDATE_COOLDOWN_MS;
      Serial.printf("[jamdet] candidate timeout %.2f MHz, scan resumes\n",
                    kFreqHz[freqIdx] / 1000000.0);
    } else if (verifyStrong) {
      if (candidateVerifySinceMs == 0) candidateVerifySinceMs = now;
      if (now - candidateVerifySinceMs >= JD_VERIFY_MS) {
        jamActive = true;
        jamStartMs = now;
        jamPeakDbm = st.peakDbm;
        jamClearSinceMs = 0;
        eventCount++;
        s_disp.events = 0xFFFFFFFFu;
      }
    } else if (strong) {
      candidateVerifySinceMs = 0; // still here, sustain clock restarts
    } else {
      jdClearCandidate();         // burst ended: not jamming
    }
  } else if (strong &&
             (absStrong ||
              (int32_t)(now - candidateCooldownUntilMs[freqIdx]) >= 0)) {
    candidate = true;             // lock this freq and verify
    candidateSinceMs = now ? now : 1;
    candidateVerifySinceMs = verifyStrong ? now : 0;
  }

  // Slow baseline tracking only while quiet, and upward far slower
  // than downward, so a starting jammer is never learned as "noise".
  // Exception: during post-timeout cooldown adaptation is allowed
  // even at high duty -- that signal already failed verification,
  // and blocking adaptation there was what pinned the baseline
  // (and, via re-locking, the scan) forever. The upward rate
  // stays the slow quiet rate, and an absolute-strong signal
  // re-arms the candidate above, which blocks adaptation again.
  const bool cooling =
      (int32_t)(now - candidateCooldownUntilMs[freqIdx]) < 0;
  if (!candidate && !jamActive && (st.duty < 0.30f || cooling)) {
    const float rate = (st.meanDbm < base) ? 0.05f : 0.005f;
    float nb = base + rate * ((float)st.meanDbm - base);
    if (nb < -105.0f) nb = -105.0f;
    if (nb > -70.0f) nb = -70.0f;
    baselineDbm[freqIdx] = nb;
  }

  lastActivity = !jamActive &&
      (candidate || (st.duty >= 0.25f && st.meanDbm > base + 8.0f));
  return jamActive ? 2 : (lastActivity ? 1 : 0);
}

static bool edge(int pin, bool& prev) {
  const bool now = isPhysicalButtonPressed(pin);
  const bool e = now && !prev;
  prev = now;
  return e;
}

static void handleInput() {
  const bool navFreqDown = featureHasTouchNavBar() && isTouchNavButtonPressedEdge(BTN_LEFT);
  const bool navFreqUp = featureHasTouchNavBar() && isTouchNavButtonPressedEdge(BTN_RIGHT);
  const bool navReset = featureHasTouchNavBar() && isTouchNavButtonPressedEdge(BTN_UP);
  const bool navLog = featureHasTouchNavBar() && isTouchNavButtonPressedEdge(BTN_DOWN);

  if (edge(BTN_LEFT, prevLeft) || navFreqDown) {
    jdManualFreqStep(-1); // manual lock (queued if calibrating)
  }
  if (edge(BTN_RIGHT, prevRight) || navFreqUp) {
    jdManualFreqStep(+1);
  }
  if (edge(BTN_UP, prevUp) || navReset) {
    soundPlay(SoundFx::ScanStart); // back to AUTO scan + recalibrate
    jdResetStats();
  }
  if (edge(BTN_DOWN, prevDown) || navLog) {
    logEnabled = !logEnabled;
    s_disp.logOn = !logEnabled;
    soundPlay(logEnabled ? SoundFx::ToggleOn : SoundFx::ToggleOff);
  }
}

static void exitCleanup() {
  ELECHOUSE_cc1101.setSidle();
#if defined(CC1101_CS)
  pinMode(CC1101_CS, OUTPUT);
  digitalWrite(CC1101_CS, HIGH);
#endif
  pinMode(SUBGHZ_TX_PIN, INPUT);
  restoreSdAfterSharedSpi();
}

void Setup() {
  if (!rfModuleCheckOrWarn(true)) { feature_exit_requested = true; return; }
  pauseBackgroundRadioTasks(); // Mark 1.29 jam-detect
  setTouchButtonInputEnabled(true);
  setTouchNavLabels("Freq-", "Log", "Exit", "Auto", "Freq+"); // Mark 1.34

  holdSdInactiveOnSharedSpi();
  reclaimSharedSpiBus();

#if defined(SD_CS)
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
#endif
#if defined(CC1101_CS)
  pinMode(CC1101_CS, OUTPUT);
  digitalWrite(CC1101_CS, HIGH);
#endif

  samplingPeriod = round(1000000.0 * (1.0 / JD_SAMPLE_HZ));

  // Mark 1.34: every entry starts in AUTO with a fresh calibration
  // sweep -- no stale baseline, no inherited jam state.
  for (uint8_t i = 0; i < kFreqCount; i++) baselineDbm[i] = -95.0f;
  autoScan = true;
  baselineReady = false;
  calibPos = 0;
  scanPos = 0;
  freqIdx = kScanOrder[0];
  jdClearCandidate();
  for (uint8_t i = 0; i < kFreqCount; i++) candidateCooldownUntilMs[i] = 0;
  pendingManualFreqIdx = -1;
  jamClearSinceMs = 0;
  jamActive = false;
  eventCount = 0;
  lastActivity = false;
  logMounted = false;
  prevLeft = prevRight = prevUp = prevDown = false;
  jdInvalidateAll();

  cc1101BeginRx();
  tuneTo(freqIdx);

#if HAS_PCF8574_BUTTONS
  pcf.pinMode(BTN_LEFT, INPUT_PULLUP);
  pcf.pinMode(BTN_RIGHT, INPUT_PULLUP);
  pcf.pinMode(BTN_UP, INPUT_PULLUP);
  pcf.pinMode(BTN_DOWN, INPUT_PULLUP);
  pcf.pinMode(BTN_SELECT, INPUT_PULLUP);
#endif

  tft.setRotation(TFT_ROTATION);
  subghzClearBody(TFT_BLACK);
  drawStatusBar(readBatteryVoltage(), true);
  subghzRedrawNavChrome();
  setupTouchscreen();
  jdRunUI();
  jdDrawStaticChrome();
  jdDrawStatusBox(3); // SCANNING... while calibrating, never DETECTED
}

void Exit() { exitCleanup(); } // Mark 1.31 dispatcher-called

void Loop() {
  if (feature_active && (feature_exit_requested || featureExitButtonPressed())) {
    exitCleanup();
    feature_exit_requested = true;
    return;
  }

  maintainTouchNavBar();
  jdRunUI();
  handleInput();

  uint8_t state;
  if (!baselineReady) {
    // Calibration sweep: measure every frequency's ambient mean.
    // Status stays SCANNING...; detection is impossible here, so
    // entry can never false-positive.
    tuneTo(kScanOrder[calibPos]);
    const WindowStat st = sampleWindow();
    baselineDbm[freqIdx] = (float)st.meanDbm;
    lastMeanDbm = st.meanDbm;
    lastDuty = st.duty;
    calibPos++;
    if (calibPos >= kFreqCount) {
      // Cap each baseline near the quietest band: a jammer already
      // running on one frequency cannot raise its own threshold.
      float quietest = baselineDbm[0];
      for (uint8_t i = 1; i < kFreqCount; i++) {
        if (baselineDbm[i] < quietest) quietest = baselineDbm[i];
      }
      for (uint8_t i = 0; i < kFreqCount; i++) {
        if (baselineDbm[i] > quietest + 12.0f) {
          baselineDbm[i] = quietest + 12.0f;
        }
        if (baselineDbm[i] < -105.0f) baselineDbm[i] = -105.0f;
        if (baselineDbm[i] > -70.0f) baselineDbm[i] = -70.0f;
      }
      baselineReady = true;
      scanPos = 0;
      Serial.printf("[jamdet] calibrated, quietest %.0f dBm\n", quietest);
      if (pendingManualFreqIdx >= 0) {
        // Freq-/+ pressed during calibration: honour it now that
        // the sweep no longer owns the tuner, instead of staying
        // on the last calibration frequency.
        autoScan = false;
        tuneTo((uint8_t)pendingManualFreqIdx);
        pendingManualFreqIdx = -1;
        Serial.printf("[jamdet] manual freq %.2f MHz (queued in calib)\n",
                      kFreqHz[freqIdx] / 1000000.0);
      }
    }
    state = 3;
  } else {
    // AUTO: hop common-first until a candidate locks the frequency
    // for sustained verification. Manual/candidate/jam: stay put.
    if (autoScan && !candidate && !jamActive) {
      scanPos = (uint8_t)((scanPos + 1) % kFreqCount);
      tuneTo(kScanOrder[scanPos]);
    }
    const WindowStat st = sampleWindow();
    state = evaluate(st);
  }

  jdUpdateInfo(lastMeanDbm, (int)(lastDuty * 100.0f));
  jdDrawStatusBox(state);
  { // Mark 1.34: waveform at ~12fps is plenty; full redraw every
    // window (~440 line draws) was starving RSSI sampling/touch.
    static uint32_t s_lastWaveMs = 0;
    if (millis() - s_lastWaveMs >= 80) {
      s_lastWaveMs = millis();
      jdDrawWaveform(state);
    }
  }
}

}  // namespace jammingdetector

/* RF433 (Switch 5): dedicated 433 MHz OOK/ASK module, separate from
 * the CC1101 SubGHz path. Manual/Bruce "M5 Pin 22/27" are logical
 * M5Stack pin names, NOT NM-CYD-C5 GPIOs: on this board GPIO27 is
 * the WS2812 LED and GPIO22 is not routed to the HAT. Arming the
 * RCSwitch ISR on GPIO27 fired it on LED/noise edges (interrupt
 * storm) and the tight feature loop never yielded -> task WDT
 * restart on entry (Nabin hardware test 2026-12-22). The HAT DIP
 * switch routes every module to the shared GPIO8/9 pair (IR TX8/
 * RX9, CC1101 GDO0=8/CS=9, nRF CE8/CSN9), so RF433 uses TX=8,
 * RX=9. Fixed-code capture/replay only; no rolling code. */
namespace Rf433 {
static RCSwitch s_rf;
static bool s_armed = false, s_have = false, s_dirty = true;
static uint32_t s_value = 0; static uint16_t s_bits = 0, s_proto = 0, s_pulse = 0;
static constexpr int kTxPin = IR_TX_PIN, kRxPin = IR_RX_PIN; // GPIO8/9 on NM-CYD-C5
static void draw() {
  subghzClearBody(FEATURE_BG);
  drawStatusBar(readBatteryVoltage(), true);
  tft.setTextFont(2); tft.setTextColor(GREEN, FEATURE_BG);
  tft.setCursor(12, 30); tft.print("RF433 // SWITCH 5");
  tft.setTextFont(1); tft.setTextColor(UI_TEXT, FEATURE_BG);
  tft.setCursor(12, 56); tft.print("433 MHz OOK/ASK module");
  tft.setCursor(12, 70); tft.print("Set HAT Switch 5 ON first.");
  tft.setCursor(12, 84); tft.print("Fixed-code capture / replay only.");
  tft.setCursor(12, 98); tft.print("Rolling code: NOT supported.");
  tft.setTextFont(2);
  if (s_have) {
    char buf[48];
    snprintf(buf, sizeof(buf), "Code: %lu", (unsigned long)s_value);
    tft.setTextColor(GREEN, FEATURE_BG); tft.setCursor(12, 126); tft.print(buf);
    snprintf(buf, sizeof(buf), "%u bits  Proto %u", s_bits, s_proto);
    tft.setTextColor(UI_TEXT, FEATURE_BG); tft.setCursor(12, 150); tft.print(buf);
    snprintf(buf, sizeof(buf), "Pulse %u us", s_pulse);
    tft.setCursor(12, 174); tft.print(buf);
    tft.setCursor(12, 206); tft.print("Tap SEND to replay.");
  } else {
    tft.setTextColor(UI_TEXT, FEATURE_BG);
    tft.setCursor(12, 126); tft.print("Listening...");
    tft.setTextFont(1);
    tft.setCursor(12, 152); tft.print("Hold your 433 MHz remote");
    tft.setCursor(12, 166); tft.print("button near the HAT.");
  }
  subghzRedrawNavChrome(); s_dirty = false;
}
void setup() {
  pauseBackgroundRadioTasks();
  setTouchButtonInputEnabled(true);
  setTouchNavLabels("Clear", "", "Exit", "Send", "");
  s_have = false; s_dirty = true;
  if (s_armed) { s_rf.disableReceive(); s_armed = false; }
  detachInterrupt(digitalPinToInterrupt(kRxPin));
  pinMode(kTxPin, INPUT);
  pinMode(kRxPin, INPUT_PULLUP);
  draw();                       // TFT/touch first, ISR armed last
  yield(); delay(10);
  s_rf.enableReceive(kRxPin); s_armed = true; s_rf.resetAvailable();
}
void loop() {
  if (feature_exit_requested || featureExitButtonPressed()) { feature_exit_requested = true; return; }
  maintainTouchNavBar();
  if (s_armed && s_rf.available()) {
    uint32_t v = s_rf.getReceivedValue();
    if (v) {
      s_value = v; s_bits = s_rf.getReceivedBitlength();
      s_proto = s_rf.getReceivedProtocol(); s_pulse = s_rf.getReceivedDelay();
      s_have = true; s_dirty = true; soundPlay(SoundFx::Select);
    }
    s_rf.resetAvailable();
  }
  if (isTouchNavButtonPressedEdge(BTN_LEFT)) {
    s_have = false; s_dirty = true; subghzWaitNavRelease(BTN_LEFT);
  }
  if (isTouchNavButtonPressedEdge(BTN_UP)) {
    if (s_have) {
      if (s_armed) { s_rf.disableReceive(); s_armed = false; }
      pinMode(kTxPin, OUTPUT); digitalWrite(kTxPin, LOW);
      s_rf.enableTransmit(kTxPin);
      if (s_pulse) s_rf.setProtocol(s_proto, s_pulse); else s_rf.setProtocol(s_proto);
      s_rf.setRepeatTransmit(8);
      s_rf.send(s_value, s_bits);
      s_rf.disableTransmit(); pinMode(kTxPin, INPUT);
      pinMode(kRxPin, INPUT_PULLUP); yield(); s_rf.enableReceive(kRxPin); s_armed = true; s_rf.resetAvailable();
      soundPlay(SoundFx::Select);
    }
    subghzWaitNavRelease(BTN_UP);
  }
  if (s_dirty) draw();
  delay(5);  // feed idle/task-WDT; RCSwitch ISR keeps capturing
}
void exit() {
  if (s_armed) { s_rf.disableReceive(); s_armed = false; }
  detachInterrupt(digitalPinToInterrupt(kRxPin));
  s_rf.disableTransmit();
  pinMode(kTxPin, INPUT);              // GPIO8 shared module pin
  pinMode(kRxPin, OUTPUT);             // GPIO9 = module CS, idle high
  digitalWrite(kRxPin, HIGH);
}
}  // namespace Rf433
