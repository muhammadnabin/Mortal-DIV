/* Mortal DIV Mark 1.0.0 — RF433 advanced capture / replay.
 *
 * Hardware: NM-CYD-C5 + NM-RF-HAT, HAT Switch 5 selects the dedicated
 * fixed-frequency 433 MHz OOK/ASK module. Bruce's NM-CYD-C5 board
 * definition routes 433 TX to GPIO8 and 433 RX to GPIO9 (the same
 * shared HAT pair as IR TX8/RX9, CC1101 GDO0=8/CS=9 and nRF24
 * CE=8/CSN=9). Manual/Bruce "M5 Pin 22/27" values are logical M5
 * names for a different board and must never be used as GPIOs here:
 * GPIO27 is this board's WS2812 LED.
 *
 * Why this file does not use the stock RCSwitch receiver: that ISR
 * records unsigned durations only, has no AGC-glitch filtering, and
 * only attempts a decode when two long sync gaps match within
 * 200 us. A noisy superheterodyne/AGC receiver output can therefore
 * produce plenty of edges while the UI still looks completely dead.
 * The receiver below timestamps signed high/low durations, filters
 * short glitches at several thresholds, decodes a single complete
 * EV1527/PT2262-style frame (and the other classic fixed-code
 * protocol timings), and exposes edge/decode diagnostics so "no
 * edges" is visibly different from "edges but decode failed".
 *
 * Honest limits: Switch 5 is a fixed ~433 MHz digital OOK module.
 * There is no frequency tuning, RSSI or spectrum in RF433; those are
 * CC1101 SubGHz functions. Fixed/learning codes only — no rolling
 * code support, no jammer and no brute-force mode here.
 */
#include <algorithm>
#include <cstring>
#include <driver/gpio.h>

#include "KeyboardUI.h"
#include "Touchscreen.h"
#include "config.h"
#include "shared.h"
#include "sound.h"

namespace Rf433 {
namespace {

constexpr int kTxPin = IR_TX_PIN;  // GPIO8 on NM-CYD-C5
constexpr int kRxPin = IR_RX_PIN;  // GPIO9 on NM-CYD-C5
constexpr uint8_t kMaxProfiles = 32;
constexpr uint8_t kMaxHistory = 24;
constexpr uint8_t kListPageSize = 5;
constexpr uint32_t kStorageMagic = 0x34334652u;  // "RF44" little-endian
constexpr const char* kRfDir = "/rf433";
constexpr const char* kProfilesPath = "/rf433/profiles.bin";
constexpr const char* kProfilesTmpPath = "/rf433/profiles.tmp";
constexpr const char* kHistoryPath = "/rf433/history.bin";
constexpr const char* kHistoryTmpPath = "/rf433/history.tmp";

enum class Screen : uint8_t { Capture, Saved, History, Manual, Diagnostics };
enum class Source : uint8_t { Capture = 0, Manual = 1, Saved = 2, History = 3 };

struct __attribute__((packed)) Record {
  char name[20];
  uint32_t value;
  uint8_t bits;
  uint8_t protocol;
  uint16_t pulseUs;
  uint8_t repeat;
  uint8_t source;
  uint16_t count;
  uint32_t seq;
};

struct __attribute__((packed)) StorageHeader {
  uint32_t magic;
  uint16_t version;
  uint16_t count;
  uint16_t recordSize;
  uint16_t reserved;
  uint32_t generation;
};

struct ProtocolDef {
  uint16_t nominalPulse;
  uint8_t syncHigh;
  uint8_t syncLow;
  uint8_t zeroHigh;
  uint8_t zeroLow;
  uint8_t oneHigh;
  uint8_t oneLow;
  bool inverted;
};

// Classic fixed-code OOK timings (protocol numbers match RCSwitch TX).
constexpr ProtocolDef kProtocols[12] = {
    {350, 1, 31, 1, 3, 3, 1, false},    // 1: EV1527 / PT2262 / Princeton
    {650, 1, 10, 1, 2, 2, 1, false},    // 2
    {100, 30, 71, 4, 11, 9, 6, false},  // 3
    {380, 1, 6, 1, 3, 3, 1, false},     // 4
    {500, 6, 14, 1, 2, 2, 1, false},    // 5
    {450, 23, 1, 1, 2, 2, 1, true},     // 6
    {150, 2, 62, 1, 6, 6, 1, false},    // 7
    {200, 3, 130, 7, 16, 3, 16, false}, // 8
    {200, 130, 7, 16, 7, 16, 3, true},  // 9
    {365, 18, 1, 3, 1, 1, 3, true},     // 10
    {270, 36, 1, 1, 2, 2, 1, true},     // 11
    {320, 36, 1, 1, 2, 2, 1, true},     // 12
};

Screen s_screen = Screen::Capture;
bool s_dirty = true;
bool s_haveCurrent = false;
Record s_current{};
uint8_t s_currentRepeat = 0;
uint32_t s_lastDecodeMs = 0;
uint32_t s_lastCaptureSoundMs = 0;

Record s_profiles[kMaxProfiles]{};
uint8_t s_profileCount = 0;
uint32_t s_profileGeneration = 0;
int s_savedSel = 0;
uint32_t s_savedDeleteArmUntil = 0;

Record s_history[kMaxHistory]{};
uint8_t s_historyCount = 0;
uint32_t s_historyGeneration = 0;
int s_historySel = 0;
bool s_historyDirty = false;
uint32_t s_historyPersistDueMs = 0;
uint32_t s_historyDeleteArmUntil = 0;
uint32_t s_historyClearArmUntil = 0;

Record s_draft{};
int s_editingProfile = -1;
uint8_t s_manualField = 0;  // 0 name, 1 dec, 2 hex, 3 bits, 4 proto, 5 pulse, 6 repeat

String s_status = "Listening";
uint32_t s_statusUntilMs = 0;
String s_storageStatus = "NVS";
bool s_sdProfilesLoaded = false;
bool s_sdHistoryLoaded = false;

uint32_t s_lastDynamicDrawMs = 0;
uint32_t s_lastTouchPollMs = 0;
bool s_contentTouchDown = false;

// ---- RX ISR state ---------------------------------------------------------
constexpr uint16_t kRingSize = 1024;
volatile int32_t s_ring[kRingSize]{};
volatile uint16_t s_ringHead = 0;
volatile uint16_t s_ringTail = 0;
volatile bool s_rxActive = false;
volatile uint8_t s_rxLevel = 0;
volatile uint32_t s_rxLastEdgeUs = 0;
volatile uint32_t s_edgeCount = 0;
volatile uint32_t s_overflowCount = 0;
volatile int s_activeRxPin = kRxPin;
bool s_internalPullup = false;  // default: board pull-up only, like Bruce

uint32_t s_glitchCount = 0;
uint32_t s_syncCount = 0;
uint32_t s_framesOk = 0;
uint32_t s_framesFailed = 0;
uint16_t s_minPulseUs = 0;
uint16_t s_maxPulseUs = 0;
uint32_t s_lastEdgeMs = 0;
uint32_t s_edgeRate = 0;
uint32_t s_edgeRateSnapshot = 0;
uint32_t s_edgeRateMs = 0;
String s_decodeStatus = "NO EDGES YET";
String s_lastFailReason = "none";
int32_t s_lastRaw[10]{};
uint8_t s_lastRawCount = 0;
uint16_t s_lastSegmentLen = 0;

constexpr uint16_t kSegmentMax = 96;
int32_t s_segment[kSegmentMax]{};
uint16_t s_segmentLen = 0;
int32_t s_prevDelimiter = 0;
uint32_t s_segmentStartMs = 0;
Record s_pendingCandidate{};
uint8_t s_pendingCount = 0;
uint32_t s_pendingMs = 0;

RCSwitch s_tx;

void drawScreen();
void drawDynamic();
void setNavLabels();
void armReceive();
void disarmReceive();
bool persistProfiles(bool allowSdRemount);
bool persistHistory(bool allowSdRemount);
void refreshStorageFromSd(bool allowSdRemount);
void openManual(const Record& rec, int editingProfile);
bool sendRecord(const Record& rec, const char* label);

uint32_t nowMs() { return millis(); }

void setStatus(const String& text, uint32_t holdMs = 2600) {
  s_status = text;
  s_statusUntilMs = nowMs() + holdMs;
  s_dirty = true;
}

bool statusActive() {
  return (int32_t)(nowMs() - s_statusUntilMs) < 0;
}

int contentBottom() {
  return featureHasTouchNavBar() ? touchNavContentBottomY() : tft.height();
}

void clearBody() {
  if (featureHasTouchNavBar()) {
    featureClearContent(FEATURE_BG);
  } else {
    tft.fillScreen(FEATURE_BG);
  }
  MortalUI::gridBg(20, contentBottom());
}

String fitText(String text, int maxWidth, uint8_t font = 1) {
  tft.setTextFont(font);
  tft.setTextSize(1);
  if ((int)tft.textWidth(text) <= maxWidth) return text;
  while (text.length() > 1 && (int)tft.textWidth(text + "...") > maxWidth) {
    text.remove(text.length() - 1);
  }
  return text + "...";
}

void drawText(int x, int y, const String& text, uint16_t color,
              uint16_t bg = FEATURE_BG, uint8_t font = 1) {
  tft.setTextFont(font);
  tft.setTextSize(1);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(color, bg);
  tft.setCursor(x, y);
  tft.print(text);
}

void drawButton(int x, int y, int w, int h, const char* label,
                bool primary = false, bool danger = false, bool disabled = false) {
  FeatureUI::drawButtonRect(
      x, y, w, h, label,
      danger ? FeatureUI::ButtonStyle::Danger
             : (primary ? FeatureUI::ButtonStyle::Primary
                        : FeatureUI::ButtonStyle::Secondary),
      false, disabled, 1);
}

bool hitRect(int x, int y, int rx, int ry, int rw, int rh) {
  return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

String recordName(const Record& rec) {
  char buf[sizeof(rec.name) + 1]{};
  memcpy(buf, rec.name, sizeof(rec.name));
  buf[sizeof(rec.name)] = '\0';
  String name = String(buf);
  name.trim();
  return name.length() ? name : String("RF433");
}

void setRecordName(Record& rec, const String& name) {
  memset(rec.name, 0, sizeof(rec.name));
  String clean;
  for (size_t i = 0; i < name.length() && clean.length() < sizeof(rec.name) - 1; ++i) {
    char c = name[i];
    if (c >= 32 && c <= 126) clean += c;
  }
  clean.trim();
  if (!clean.length()) clean = "RF433";
  strncpy(rec.name, clean.c_str(), sizeof(rec.name) - 1);
}

String hexText(const Record& rec, bool prefix = true) {
  char buf[16];
  const int digits = std::max(2, (rec.bits + 3) / 4);
  snprintf(buf, sizeof(buf), "%0*lX", digits, (unsigned long)rec.value);
  return prefix ? String("0x") + buf : String(buf);
}

String binaryText(const Record& rec, int firstBit, int bitCount) {
  String out;
  for (int i = 0; i < bitCount; ++i) {
    const int bitIndex = firstBit - i;
    if (bitIndex < 0) break;
    if (i > 0 && (i % 4) == 0) out += ' ';
    out += (rec.value & (1ul << bitIndex)) ? '1' : '0';
  }
  return out;
}

bool valueFitsBits(uint32_t value, uint8_t bits) {
  if (bits >= 32) return true;
  if (bits == 0) return false;
  return value < (1ul << bits);
}

bool validateRecord(const Record& rec, String& error) {
  if (rec.bits < 1 || rec.bits > 32) {
    error = "Bits must be 1-32";
    return false;
  }
  if (!valueFitsBits(rec.value, rec.bits)) {
    error = "Code too large for bits";
    return false;
  }
  if (rec.protocol < 1 || rec.protocol > 12) {
    error = "Protocol must be 1-12";
    return false;
  }
  if (rec.pulseUs < 50 || rec.pulseUs > 2000) {
    error = "Pulse must be 50-2000 us";
    return false;
  }
  if (rec.repeat < 1 || rec.repeat > 20) {
    error = "Repeat must be 1-20";
    return false;
  }
  error = "";
  return true;
}

bool sameCode(const Record& a, const Record& b) {
  return a.value == b.value && a.bits == b.bits && a.protocol == b.protocol;
}

String suggestedName(const Record& rec) {
  // EV1527 A/B/C/D buttons commonly use low-nibble values 1/2/4/8.
  if (rec.bits == 24 && rec.protocol == 1) {
    switch (rec.value & 0x0Fu) {
      case 1: return "Remote A";
      case 2: return "Remote B";
      case 4: return "Remote C";
      case 8: return "Remote D";
      default: break;
    }
  }
  return "RF433 " + hexText(rec, false);
}

Record makeDefaultDraft() {
  Record rec{};
  setRecordName(rec, "Remote A");
  rec.value = 0;
  rec.bits = 24;
  rec.protocol = 1;
  rec.pulseUs = 350;
  rec.repeat = 8;
  rec.source = (uint8_t)Source::Manual;
  rec.count = 0;
  rec.seq = 0;
  return rec;
}

// ---- Persistent profiles / history (SD primary, NVS fallback) -------------
bool recordLooksValid(const Record& rec) {
  String error;
  return validateRecord(rec, error);
}

uint8_t sanitizeRecords(Record* records, uint8_t count, uint8_t maxCount) {
  uint8_t out = 0;
  for (uint8_t i = 0; i < count && out < maxCount; ++i) {
    Record rec = records[i];
    rec.name[sizeof(rec.name) - 1] = '\0';
    if (rec.repeat < 1) rec.repeat = 8;
    if (rec.repeat > 20) rec.repeat = 20;
    if (!recordLooksValid(rec)) continue;
    records[out++] = rec;
  }
  return out;
}

bool loadRecordsNvs(const char* blobKey, const char* genKey, Record* records,
                    uint8_t maxCount, uint8_t& countOut, uint32_t& generationOut) {
  Preferences prefs;
  if (!prefs.begin("rf433", true)) return false;
  const size_t bytes = prefs.getBytesLength(blobKey);
  generationOut = prefs.getUInt(genKey, 0);
  if (bytes == 0 || (bytes % sizeof(Record)) != 0) {
    prefs.end();
    return false;
  }
  const size_t wanted = std::min(bytes, (size_t)maxCount * sizeof(Record));
  const size_t got = prefs.getBytes(blobKey, records, wanted);
  prefs.end();
  if (got != wanted) return false;
  countOut = sanitizeRecords(records, (uint8_t)(wanted / sizeof(Record)), maxCount);
  return true;
}

bool saveRecordsNvs(const char* blobKey, const char* genKey, const Record* records,
                    uint8_t count, uint32_t generation) {
  Preferences prefs;
  if (!prefs.begin("rf433", false)) return false;
  const size_t bytes = (size_t)count * sizeof(Record);
  const size_t put = bytes ? prefs.putBytes(blobKey, records, bytes) : prefs.putBytes(blobKey, "", 0);
  prefs.putUInt(genKey, generation);
  prefs.end();
  return put == bytes;
}

bool ensureRfDir() {
  if (SD.exists(kRfDir)) return true;
  if (SD.mkdir(kRfDir)) return true;
  return SD.mkdir("rf433");
}

bool loadRecordsSdFile(const char* path, Record* records, uint8_t maxCount,
                       uint8_t& countOut, uint32_t& generationOut) {
  if (!SD.exists(path)) return false;
  File f = SD.open(path, FILE_READ);
  if (!f) return false;
  StorageHeader h{};
  if (f.read((uint8_t*)&h, sizeof(h)) != (int)sizeof(h)) {
    f.close();
    return false;
  }
  if (h.magic != kStorageMagic || h.version != 1 ||
      h.recordSize != sizeof(Record) || h.count > maxCount) {
    f.close();
    return false;
  }
  const size_t bytes = (size_t)h.count * sizeof(Record);
  const size_t got = bytes ? f.read((uint8_t*)records, bytes) : 0;
  f.close();
  if (got != bytes) return false;
  countOut = sanitizeRecords(records, (uint8_t)h.count, maxCount);
  generationOut = h.generation;
  return true;
}

bool loadRecordsSd(const char* path, const char* tmpPath, Record* records,
                   uint8_t maxCount, uint8_t& countOut, uint32_t& generationOut) {
  if (loadRecordsSdFile(path, records, maxCount, countOut, generationOut)) return true;
  // A power loss between remove/rename leaves the complete .tmp behind.
  return loadRecordsSdFile(tmpPath, records, maxCount, countOut, generationOut);
}

bool saveRecordsSd(const char* path, const char* tmpPath, const Record* records,
                   uint8_t count, uint32_t generation) {
  if (!ensureRfDir()) return false;
  if (SD.exists(tmpPath)) SD.remove(tmpPath);
  File f = SD.open(tmpPath, FILE_WRITE);
  if (!f) return false;
  StorageHeader h{};
  h.magic = kStorageMagic;
  h.version = 1;
  h.count = count;
  h.recordSize = sizeof(Record);
  h.reserved = 0;
  h.generation = generation;
  bool ok = f.write((const uint8_t*)&h, sizeof(h)) == sizeof(h);
  const size_t bytes = (size_t)count * sizeof(Record);
  if (ok && bytes) ok = f.write((const uint8_t*)records, bytes) == bytes;
  f.flush();
  f.close();
  if (!ok) return false;
  if (SD.exists(path)) SD.remove(path);
  if (SD.rename(tmpPath, path)) return true;
  // Some FAT drivers dislike rename after remove; fall back to a direct write.
  File direct = SD.open(path, FILE_WRITE);
  if (!direct) return false;
  ok = direct.write((const uint8_t*)&h, sizeof(h)) == sizeof(h);
  if (ok && bytes) ok = direct.write((const uint8_t*)records, bytes) == bytes;
  direct.flush();
  direct.close();
  if (ok) SD.remove(tmpPath);
  return ok;
}

void updateStorageStatus(bool sdOk, bool nvsOk) {
  if (sdOk && nvsOk) s_storageStatus = "SD + NVS";
  else if (sdOk) s_storageStatus = "SD only";
  else if (nvsOk) s_storageStatus = "NVS (no SD)";
  else s_storageStatus = "SAVE FAILED";
}

bool persistProfiles(bool allowSdRemount) {
  s_profileGeneration++;
  bool sdOk = false;
  if (allowSdRemount ? isSDCardAvailable(true) : isSDCardAvailable(false)) {
    sdOk = saveRecordsSd(kProfilesPath, kProfilesTmpPath, s_profiles,
                         s_profileCount, s_profileGeneration);
    if (sdOk) s_sdProfilesLoaded = true;
  }
  const bool nvsOk = saveRecordsNvs("profiles", "profGen", s_profiles,
                                    s_profileCount, s_profileGeneration);
  updateStorageStatus(sdOk, nvsOk);
  return sdOk || nvsOk;
}

bool persistHistory(bool allowSdRemount) {
  s_historyGeneration++;
  bool sdOk = false;
  if (allowSdRemount ? isSDCardAvailable(true) : isSDCardAvailable(false)) {
    sdOk = saveRecordsSd(kHistoryPath, kHistoryTmpPath, s_history,
                         s_historyCount, s_historyGeneration);
    if (sdOk) s_sdHistoryLoaded = true;
  }
  const bool nvsOk = saveRecordsNvs("history", "histGen", s_history,
                                    s_historyCount, s_historyGeneration);
  if (sdOk || nvsOk) s_historyDirty = false;
  updateStorageStatus(sdOk, nvsOk);
  return sdOk || nvsOk;
}

void loadStorageInitial() {
  s_profileCount = 0;
  s_historyCount = 0;
  loadRecordsNvs("profiles", "profGen", s_profiles, kMaxProfiles,
                 s_profileCount, s_profileGeneration);
  loadRecordsNvs("history", "histGen", s_history, kMaxHistory,
                 s_historyCount, s_historyGeneration);
  s_storageStatus = "NVS";
  // Only use an already-mounted card here so entering RF433 stays fast
  // when no card is inserted. Saved/History refresh can remount later.
  refreshStorageFromSd(false);
}

void refreshStorageFromSd(bool allowSdRemount) {
  if (!(allowSdRemount ? isSDCardAvailable(true) : isSDCardAvailable(false))) {
    if (allowSdRemount) s_storageStatus = "NVS (no SD)";
    return;
  }

  Record sdRecords[kMaxProfiles]{};
  uint8_t sdCount = 0;
  uint32_t sdGeneration = 0;
  if (loadRecordsSd(kProfilesPath, kProfilesTmpPath, sdRecords, kMaxProfiles,
                    sdCount, sdGeneration)) {
    if (sdGeneration >= s_profileGeneration) {
      memcpy(s_profiles, sdRecords, sizeof(s_profiles));
      s_profileCount = sdCount;
      s_profileGeneration = sdGeneration;
      saveRecordsNvs("profiles", "profGen", s_profiles, s_profileCount,
                     s_profileGeneration);
    }
    s_sdProfilesLoaded = true;
  }

  Record sdHistory[kMaxHistory]{};
  sdCount = 0;
  sdGeneration = 0;
  if (loadRecordsSd(kHistoryPath, kHistoryTmpPath, sdHistory, kMaxHistory,
                    sdCount, sdGeneration)) {
    if (sdGeneration >= s_historyGeneration) {
      memcpy(s_history, sdHistory, sizeof(s_history));
      s_historyCount = sdCount;
      s_historyGeneration = sdGeneration;
      saveRecordsNvs("history", "histGen", s_history, s_historyCount,
                     s_historyGeneration);
    }
    s_sdHistoryLoaded = true;
  }
  s_storageStatus = "SD + NVS";
  if (s_savedSel >= s_profileCount) s_savedSel = std::max(0, (int)s_profileCount - 1);
  if (s_historySel >= s_historyCount) s_historySel = std::max(0, (int)s_historyCount - 1);
}

void historyUpsert(const Record& decoded) {
  int found = -1;
  for (int i = 0; i < s_historyCount; ++i) {
    if (sameCode(s_history[i], decoded)) {
      found = i;
      break;
    }
  }
  Record entry = decoded;
  entry.source = (uint8_t)Source::History;
  if (found >= 0) {
    entry = s_history[found];
    entry.pulseUs = decoded.pulseUs;
    entry.repeat = decoded.repeat;
    if (entry.count < 9999) entry.count++;
    if (s_screen == Screen::History) {
      // Do not reorder the list under the user's finger.
      s_history[found] = entry;
      s_historyDirty = true;
      s_historyPersistDueMs = nowMs() + 900;
      return;
    }
    for (int i = found; i > 0; --i) s_history[i] = s_history[i - 1];
  } else {
    entry.count = 1;
    setRecordName(entry, suggestedName(decoded));
    const int shift = std::min<int>(s_historyCount, kMaxHistory - 1);
    for (int i = shift; i > 0; --i) s_history[i] = s_history[i - 1];
    if (s_historyCount < kMaxHistory) s_historyCount++;
    if (s_screen == Screen::History && s_historySel < s_historyCount - 1) {
      s_historySel++;  // keep the same entry selected after insertion
    }
  }
  s_history[0] = entry;
  if (s_screen != Screen::History) s_historySel = 0;
  s_historyDirty = true;
  s_historyPersistDueMs = nowMs() + 900;
}

// ---- Capture engine -------------------------------------------------------
void IRAM_ATTR rxEdgeIsr() {
  if (!s_rxActive) return;
  const uint32_t now = micros();
  const uint8_t level = digitalRead(s_activeRxPin) ? 1 : 0;
  const uint32_t duration = now - s_rxLastEdgeUs;
  s_edgeCount++;
  if (duration > 0 && duration < 1000000u) {
    const uint16_t next = (uint16_t)((s_ringHead + 1) % kRingSize);
    if (next == s_ringTail) {
      s_overflowCount++;
    } else {
      s_ring[s_ringHead] = s_rxLevel ? (int32_t)duration : -(int32_t)duration;
      s_ringHead = next;
    }
  }
  s_rxLevel = level;
  s_rxLastEdgeUs = now;
}

void disarmReceive() {
  s_rxActive = false;
  detachInterrupt(digitalPinToInterrupt(kRxPin));
  detachInterrupt(digitalPinToInterrupt(kTxPin));
}

void armReceive() {
  disarmReceive();
  // Release any previous I2C/SPI ownership of the shared HAT pair, then
  // configure like Bruce's single-pin RF module path: RX is a plain
  // input relying on the board pull-up (internal pull-up is a
  // diagnostics option), TX is weakly pulled down so the transmitter
  // data input can never float and desense the receiver.
  Wire.end();
  gpio_reset_pin((gpio_num_t)kTxPin);
  gpio_reset_pin((gpio_num_t)kRxPin);
  if (s_activeRxPin == kRxPin) {
    // Weak pull-down, not a push-pull drive: it silences a floating
    // transmitter input without fighting anything if a HAT revision
    // ever routed this pair differently.
    pinMode(kTxPin, INPUT_PULLDOWN);
    pinMode(kRxPin, s_internalPullup ? INPUT_PULLUP : INPUT);
  } else {
    // Diagnostics-only pin test: never drive GPIO9, because on the
    // proven routing it is the receiver output.
    pinMode(kRxPin, INPUT_PULLUP);
    pinMode(kTxPin, s_internalPullup ? INPUT_PULLUP : INPUT);
  }
  s_ringHead = 0;
  s_ringTail = 0;
  s_segmentLen = 0;
  s_prevDelimiter = 0;
  s_rxLevel = digitalRead(s_activeRxPin) ? 1 : 0;
  s_rxLastEdgeUs = micros();
  s_rxActive = true;
  attachInterrupt(digitalPinToInterrupt(s_activeRxPin), rxEdgeIsr, CHANGE);
}

uint16_t filterDurations(const int32_t* in, uint16_t count, int32_t threshold,
                         int32_t* out, uint16_t outMax, uint32_t* removedOut) {
  uint16_t outCount = 0;
  uint32_t removed = 0;
  for (uint16_t i = 0; i < count; ++i) {
    const int32_t d = in[i];
    if (d == 0) continue;
    if (threshold > 0 && abs(d) < threshold) {
      removed++;
      continue;
    }
    if (outCount > 0 && ((out[outCount - 1] > 0) == (d > 0))) {
      out[outCount - 1] += d;
    } else if (outCount < outMax) {
      out[outCount++] = d;
    }
  }
  if (removedOut) *removedOut = removed;
  return outCount;
}

struct DecodeCandidate {
  bool ok = false;
  Record record{};
  float score = 1e9f;
  String failReason;
};

DecodeCandidate tryDecodeFiltered(const int32_t* d, uint16_t count,
                                  int32_t prevDelimiter, int32_t nextDelimiter) {
  DecodeCandidate best;
  best.failReason = "bad bit timing";
  if (count < 16) {
    best.failReason = "segment too short";
    return best;
  }

  // Normalise an inverted receiver output: the long sync gap is then
  // positive and every data duration has the opposite sign.
  int32_t work[kSegmentMax]{};
  const bool flip = (prevDelimiter > 4300) || (nextDelimiter > 4300);
  for (uint16_t i = 0; i < count; ++i) work[i] = flip ? -d[i] : d[i];
  int32_t syncGap = 0;
  for (int32_t delimiter : {prevDelimiter, nextDelimiter}) {
    const int32_t ad = abs(delimiter);
    if (ad > 4300 && ad < 45000) syncGap = std::max(syncGap, ad);
  }

  static constexpr uint8_t kProtocolOrder[12] = {1, 2, 4, 5, 6, 10, 11, 12, 3, 7, 8, 9};
  for (uint8_t order = 0; order < 12; ++order) {
    const uint8_t protoNo = kProtocolOrder[order];
    const ProtocolDef& p = kProtocols[protoNo - 1];
    const uint8_t syncLong = p.inverted ? p.syncHigh : p.syncLow;
    const uint8_t syncShort = p.inverted ? p.syncLow : p.syncHigh;

    for (uint16_t offset = 0; offset <= 3 && offset < count; ++offset) {
      const uint16_t dataStart = offset + (p.inverted ? 1 : 0);
      if (dataStart >= count) continue;
      if (p.inverted && work[offset] <= 0) continue;
      const uint16_t remaining = count - dataStart;
      uint8_t bitOptions[4];
      bitOptions[0] = (uint8_t)((remaining % 2) ? (remaining - 1) / 2 : remaining / 2);
      bitOptions[1] = 24;
      bitOptions[2] = 12;
      bitOptions[3] = 32;
      for (uint8_t bo = 0; bo < 4; ++bo) {
        const uint8_t bits = bitOptions[bo];
        if (bits < 8 || bits > 32) continue;
        bool duplicate = false;
        for (uint8_t earlier = 0; earlier < bo; ++earlier) {
          if (bitOptions[earlier] == bits) duplicate = true;
        }
        if (duplicate) continue;
        if (dataStart + bits * 2 > count) continue;

        // Try pulse estimates from the sync gap, from the bit-pair
        // totals, and the nominal protocol pulse. A glitch can split
        // or stretch the sync gap, so trusting the gap alone can miss
        // an otherwise clean EV1527 frame.
        float pairTotal = 0;
        for (uint8_t i = 0; i < bits; ++i) {
          pairTotal += abs(work[dataStart + i * 2]) +
                       abs(work[dataStart + i * 2 + 1]);
        }
        const float avgFactor =
            ((p.zeroHigh + p.zeroLow) + (p.oneHigh + p.oneLow)) * 0.5f;
        const float pairPulse = (pairTotal / bits) / avgFactor;
        const float pulseOptions[3] = {
            (syncGap > 4300 && syncLong > 0) ? (float)syncGap / syncLong : 0.0f,
            pairPulse,
            (float)p.nominalPulse,
        };
        for (float pulse : pulseOptions) {
        if (pulse < 40 || pulse > 2500) continue;

        float score = offset * 0.10f + (protoNo == 1 ? 0.0f : 0.05f);
        float errorSum = 0;
        if (syncGap > 4300) {
          const float expectedGap = pulse * syncLong;
          const float gapError = fabsf((float)syncGap - expectedGap) / expectedGap;
          if (gapError > 0.65f) continue;
          score += gapError * 0.5f;
        }
        if (p.inverted) {
          const float expectedPreamble = pulse * syncShort;
          const float err = fabsf((float)work[offset] - expectedPreamble);
          if (err > pulse * 1.4f + 120.0f) continue;
          score += err / pulse * 0.10f;
        }

        uint32_t value = 0;
        bool ok = true;
        for (uint8_t i = 0; i < bits; ++i) {
          const int32_t first = work[dataStart + i * 2];
          const int32_t second = work[dataStart + i * 2 + 1];
          if (!p.inverted && (first <= 0 || second >= 0)) { ok = false; break; }
          if (p.inverted && (first >= 0 || second <= 0)) { ok = false; break; }
          const float a = fabsf((float)first);
          const float b = fabsf((float)second);
          const float zeroErr = fabsf(a - pulse * p.zeroHigh) + fabsf(b - pulse * p.zeroLow);
          const float oneErr = fabsf(a - pulse * p.oneHigh) + fabsf(b - pulse * p.oneLow);
          const float bestErr = std::min(zeroErr, oneErr);
          if (bestErr > pulse * 1.65f + 170.0f) { ok = false; break; }
          value = (value << 1) | (oneErr < zeroErr ? 1u : 0u);
          errorSum += bestErr / pulse;
        }
        if (!ok) continue;

        // Normalise by bit count: an unnormalised sum always favours
        // decoding only the first 12 bits of a 24-bit EV1527 frame.
        // Prefer the exact derived length and protocol 1 / 24-bit
        // EV1527 when scores are otherwise close.
        score += errorSum / bits;
        if (bo != 0) score += 0.35f;
        if (protoNo == 1 && bits == 24) score -= 0.05f;
        if (score < best.score) {
          best.ok = true;
          best.score = score;
          best.record = makeDefaultDraft();
          best.record.value = value;
          best.record.bits = bits;
          best.record.protocol = protoNo;
          best.record.pulseUs = (uint16_t)std::max(50.0f, std::min(2000.0f, pulse + 0.5f));
          best.record.repeat = 8;
          best.record.source = (uint8_t)Source::Capture;
          setRecordName(best.record, suggestedName(best.record));
        }
        }  // pulse options
      }
    }
  }
  return best;
}

void acceptDecoded(const Record& decoded) {
  const uint32_t now = nowMs();
  const bool sameAsCurrent = s_haveCurrent && sameCode(s_current, decoded);
  if (sameAsCurrent && now - s_lastDecodeMs < 1800) {
    if (s_currentRepeat < 255) s_currentRepeat++;
    s_current.pulseUs = decoded.pulseUs;
  } else {
    s_current = decoded;
    s_haveCurrent = true;
    s_currentRepeat = 1;
  }
  s_lastDecodeMs = now;
  s_framesOk++;
  s_decodeStatus = "DECODED";
  s_lastFailReason = "none";
  historyUpsert(decoded);
  if ((!sameAsCurrent || now - s_lastCaptureSoundMs > 1800) &&
      now - s_lastCaptureSoundMs > 250) {
    soundPlay(SoundFx::Capture);
    s_lastCaptureSoundMs = now;
  }
  if (!sameAsCurrent) {
    setStatus(String("Captured ") + hexText(decoded), 1800);
  } else {
    s_status = String("Captured ") + hexText(decoded) + " x" +
               String(s_currentRepeat);
    s_statusUntilMs = now + 1800;
    if (s_screen == Screen::Capture) s_dirty = true;
  }
}

void decodeSegment(int32_t nextDelimiter, const char* why) {
  if (s_segmentLen == 0) return;
  s_lastSegmentLen = s_segmentLen;
  s_lastRawCount = std::min<uint16_t>(s_segmentLen, 10);
  for (uint8_t i = 0; i < s_lastRawCount; ++i) s_lastRaw[i] = s_segment[i];

  DecodeCandidate best;
  best.failReason = "no sync / bad timing";
  static constexpr int32_t kThresholds[4] = {90, 150, 220, 0};
  for (uint8_t t = 0; t < 4; ++t) {
    int32_t filtered[kSegmentMax]{};
    uint32_t removed = 0;
    const uint16_t count = filterDurations(s_segment, s_segmentLen,
                                           kThresholds[t], filtered,
                                           kSegmentMax, &removed);
    DecodeCandidate candidate =
        tryDecodeFiltered(filtered, count, s_prevDelimiter, nextDelimiter);
    if (t == 0) s_glitchCount += removed;
    if (candidate.ok && candidate.score < best.score) {
      best = candidate;
      if (best.score < 0.35f) break;
    } else if (!best.ok && candidate.failReason.length()) {
      best.failReason = candidate.failReason;
    }
  }

  if (best.ok && best.score > 0.95f) {
    // Marginal timing: require the identical code again before it
    // becomes a capture/history entry. AGC hash rarely repeats the
    // exact same value, while a held EV1527 button repeats ~22x/s.
    if (s_pendingCount > 0 && sameCode(s_pendingCandidate, best.record) &&
        nowMs() - s_pendingMs < 600) {
      s_pendingCount++;
    } else {
      s_pendingCandidate = best.record;
      s_pendingCount = 1;
    }
    s_pendingMs = nowMs();
    if (s_pendingCount < 2) {
      best.ok = false;
      best.failReason = "marginal timing, need repeat";
    } else {
      s_pendingCount = 0;
    }
  } else if (best.ok) {
    s_pendingCount = 0;
  }

  if (best.ok) {
    acceptDecoded(best.record);
  } else {
    // Only count plausible frame-sized segments as decode failures;
    // isolated AGC hash should not flood the failure counter.
    if (s_segmentLen >= 16 || abs(s_prevDelimiter) > 4300 ||
        abs(nextDelimiter) > 4300) {
      s_framesFailed++;
      s_lastFailReason = best.failReason + " (" + why + ")";
      if (nowMs() - s_lastDecodeMs > 2000) {
        s_decodeStatus = "EDGES, NO DECODE";
      }
      if (s_screen == Screen::Capture || s_screen == Screen::Diagnostics) {
        s_dirty = true;
      }
    }
  }
  s_segmentLen = 0;
}

void processDuration(int32_t d) {
  const int32_t ad = abs(d);
  s_lastEdgeMs = nowMs();
  if (ad >= 80 && ad <= 4300) {
    if (s_minPulseUs == 0 || ad < s_minPulseUs) s_minPulseUs = (uint16_t)ad;
    if (ad > s_maxPulseUs) s_maxPulseUs = (uint16_t)ad;
  }
  if (ad > 4300) {
    if (ad < 60000) s_syncCount++;
    if (s_segmentLen > 0) decodeSegment(d, "sync gap");
    s_prevDelimiter = d;
    s_segmentStartMs = nowMs();
    return;
  }
  if (s_segmentLen == 0) s_segmentStartMs = nowMs();
  if (s_segmentLen >= kSegmentMax) {
    // Protocol 4's sync gap is below the separation limit, so several
    // frames can accumulate; try to decode the first frame before
    // discarding the segment as noise.
    decodeSegment(0, "segment full");
    s_prevDelimiter = 0;
  }
  s_segment[s_segmentLen++] = d;
}

void pollReceiver() {
  uint16_t budget = 512;
  while (s_ringTail != s_ringHead && budget-- > 0) {
    const int32_t d = s_ring[s_ringTail];
    s_ringTail = (uint16_t)((s_ringTail + 1) % kRingSize);
    processDuration(d);
  }
  if (s_segmentLen >= 16 && s_lastEdgeMs &&
      nowMs() - s_lastEdgeMs > 45) {
    decodeSegment(0, "idle end");
    s_prevDelimiter = 0;
  }
  if (nowMs() - s_edgeRateMs >= 1000) {
    s_edgeRate = s_edgeCount - s_edgeRateSnapshot;
    s_edgeRateSnapshot = s_edgeCount;
    s_edgeRateMs = nowMs();
    if (s_edgeCount == 0) {
      s_decodeStatus = "NO EDGES YET";
    } else if (nowMs() - s_lastDecodeMs > 2000 &&
               s_decodeStatus == "DECODED") {
      s_decodeStatus = "LISTENING";
    }
  }
  if (s_historyDirty && s_historyPersistDueMs &&
      (int32_t)(nowMs() - s_historyPersistDueMs) >= 0 &&
      nowMs() - s_lastDecodeMs > 800) {
    const bool wasArmed = s_rxActive;
    if (wasArmed) disarmReceive();
    persistHistory(false);
    if (wasArmed) armReceive();
    s_dirty = true;
  }
}

void resetDiagnostics(bool announce = true) {
  s_edgeCount = 0;
  s_overflowCount = 0;
  s_glitchCount = 0;
  s_syncCount = 0;
  s_framesOk = 0;
  s_framesFailed = 0;
  s_minPulseUs = 0;
  s_maxPulseUs = 0;
  s_edgeRate = 0;
  s_edgeRateSnapshot = 0;
  s_edgeRateMs = nowMs();
  s_lastRawCount = 0;
  s_lastSegmentLen = 0;
  s_lastEdgeMs = 0;
  s_lastDecodeMs = 0;
  s_decodeStatus = "NO EDGES YET";
  s_lastFailReason = "none";
  s_segmentLen = 0;
  s_prevDelimiter = 0;
  if (announce) {
    setStatus("Diagnostics reset");
    soundPlay(SoundFx::ToggleOff);
  }
}

// ---- Send / keyboard / actions -------------------------------------------
uint32_t estimatedSendMs(const Record& rec) {
  if (rec.protocol < 1 || rec.protocol > 12) return 0;
  const ProtocolDef& p = kProtocols[rec.protocol - 1];
  const uint32_t bitFactor =
      std::max<uint32_t>(p.zeroHigh + p.zeroLow, p.oneHigh + p.oneLow);
  const uint32_t frameFactor = bitFactor * rec.bits + p.syncHigh + p.syncLow;
  return (frameFactor * rec.pulseUs * rec.repeat + 999) / 1000;
}

bool sendRecord(const Record& rec, const char* label) {
  String error;
  if (!validateRecord(rec, error)) {
    setStatus(error);
    soundPlay(SoundFx::Error);
    return false;
  }
  if (s_activeRxPin != kRxPin) {
    setStatus("Restore RX GPIO9 before Send");
    soundPlay(SoundFx::Error);
    return false;
  }
  const uint32_t sendMs = estimatedSendMs(rec);
  if (sendMs > 6000) {
    setStatus("Send too long: lower repeat/pulse");
    soundPlay(SoundFx::Error);
    return false;
  }

  disarmReceive();
  clearBody();
  MortalUI::header("RF433 SEND", "SWITCH 5 // TX GPIO8");
  MortalUI::panel(10, 72, 220, 96, true);
  drawText(20, 86, String("Sending ") + label, GREEN, MortalUI::PANEL, 2);
  drawText(20, 116, hexText(rec) + "  " + String(rec.bits) + " bits",
           UI_TEXT, MortalUI::PANEL, 2);
  drawText(20, 144,
           "Proto " + String(rec.protocol) + "  Pulse " +
               String(rec.pulseUs) + " us  x" + String(rec.repeat),
           UI_TEXT, MortalUI::PANEL, 1);
  drawText(20, 188, "Exit stops after this frame.", UI_DIM_TEXT);
  redrawTouchButtonBar();
  yield();

  gpio_reset_pin((gpio_num_t)kTxPin);
  pinMode(kTxPin, OUTPUT);
  digitalWrite(kTxPin, LOW);
  s_tx.enableTransmit(kTxPin);
  s_tx.setProtocol(rec.protocol, rec.pulseUs);
  s_tx.setRepeatTransmit(1);
  soundPlay(SoundFx::Send);
  int sent = 0;
  for (uint8_t i = 0; i < rec.repeat; ++i) {
    if (feature_exit_requested || featureExitButtonPressed()) {
      feature_exit_requested = true;
      break;
    }
    s_tx.send(rec.value, rec.bits);
    sent++;
    yield();
  }
  s_tx.disableTransmit();
  digitalWrite(kTxPin, LOW);
  pinMode(kTxPin, OUTPUT);
  if (!feature_exit_requested) {
    armReceive();
    setStatus(sent == rec.repeat
                  ? String("Sent ") + label + " x" + String(sent)
                  : String("Send stopped x") + String(sent));
    soundPlay(sent ? SoundFx::Success : SoundFx::Error);
  }
  s_dirty = true;
  return sent > 0;
}

String promptText(const char* title, const char* subtitle, const String& initial,
                  uint8_t maxLen, bool hexKeyboard = false) {
  const bool wasArmed = s_rxActive;
  if (wasArmed) disarmReceive();

  OnScreenKeyboardConfig cfg{};
  cfg.titleLine1 = title;
  cfg.titleLine2 = subtitle;
  static const char* const kHexRows[2] = {"0123456789", "ABCDEF<"};
  if (hexKeyboard) {
    cfg.rows = kHexRows;
    cfg.rowCount = 2;
  } else {
    osKeyboardUseStandardLayout(cfg);
  }
  cfg.maxLen = maxLen;
  cfg.shuffleNames = nullptr;
  cfg.shuffleCount = 0;
  cfg.buttonsY = 195;
  cfg.backLabel = "Back";
  cfg.middleLabel = "Del";
  cfg.okLabel = "OK";
  cfg.enableShuffle = false;
  cfg.requireNonEmpty = true;
  cfg.maskInput = false;
  cfg.emptyErrorMsg = "Value cannot be empty";

  OnScreenKeyboardResult result = showOnScreenKeyboard(cfg, initial);
  resetTouchNavHeldState();
  waitTouchLift();
  if (wasArmed && !feature_exit_requested) armReceive();
  s_dirty = true;
  return result.accepted ? result.text : String("");
}

bool parseUnsigned(const String& text, int base, uint32_t& valueOut) {
  String s = text;
  s.trim();
  if (base == 16 && (s.startsWith("0x") || s.startsWith("0X"))) s = s.substring(2);
  if (!s.length()) return false;
  uint64_t value = 0;
  for (size_t i = 0; i < s.length(); ++i) {
    char c = s[i];
    int digit;
    if (c >= '0' && c <= '9') digit = c - '0';
    else if (base == 16 && c >= 'a' && c <= 'f') digit = 10 + c - 'a';
    else if (base == 16 && c >= 'A' && c <= 'F') digit = 10 + c - 'A';
    else return false;
    value = value * base + digit;
    if (value > 0xFFFFFFFFull) return false;
  }
  valueOut = (uint32_t)value;
  return true;
}

void goScreen(Screen screen) {
  if (s_screen == Screen::Diagnostics && screen != Screen::Diagnostics &&
      s_activeRxPin != kRxPin) {
    s_activeRxPin = kRxPin;
    armReceive();
  }
  s_screen = screen;
  s_contentTouchDown = false;
  setNavLabels();
  s_dirty = true;
}

void openManual(const Record& rec, int editingProfile) {
  s_draft = rec;
  if (s_draft.repeat < 1 || s_draft.repeat > 20) s_draft.repeat = 8;
  if (!recordName(s_draft).length()) setRecordName(s_draft, suggestedName(s_draft));
  s_editingProfile = editingProfile;
  s_manualField = 0;
  goScreen(Screen::Manual);
  soundPlay(SoundFx::ToggleOn);
}

void saveDraftProfile() {
  String error;
  if (!validateRecord(s_draft, error)) {
    setStatus(error);
    soundPlay(SoundFx::Error);
    return;
  }
  Record rec = s_draft;
  rec.source = (uint8_t)Source::Saved;
  rec.seq = nowMs();
  int index = s_editingProfile;
  if (index >= 0 && index < s_profileCount) {
    rec.count = s_profiles[index].count;
    s_profiles[index] = rec;
  } else {
    if (s_profileCount >= kMaxProfiles) {
      setStatus("Profile list full (32)");
      soundPlay(SoundFx::Error);
      return;
    }
    index = s_profileCount++;
    s_profiles[index] = rec;
  }
  s_savedSel = index;
  disarmReceive();
  const bool ok = persistProfiles(true);
  armReceive();
  setStatus(ok ? String("Saved ") + recordName(rec) + " (" + s_storageStatus + ")"
               : String("Save failed"));
  soundPlay(ok ? SoundFx::Success : SoundFx::Error);
  goScreen(Screen::Saved);
}

void deleteSelectedProfile() {
  if (s_profileCount == 0) return;
  const uint32_t now = nowMs();
  if ((int32_t)(now - s_savedDeleteArmUntil) >= 0) {
    s_savedDeleteArmUntil = now + 3000;
    setStatus("Tap DELETE again to confirm", 3000);
    soundPlay(SoundFx::Error);
    return;
  }
  s_savedDeleteArmUntil = 0;
  const String name = recordName(s_profiles[s_savedSel]);
  for (int i = s_savedSel; i + 1 < s_profileCount; ++i) {
    s_profiles[i] = s_profiles[i + 1];
  }
  s_profileCount--;
  if (s_savedSel >= s_profileCount) s_savedSel = std::max(0, (int)s_profileCount - 1);
  disarmReceive();
  const bool ok = persistProfiles(true);
  armReceive();
  setStatus(ok ? String("Deleted ") + name : String("Delete save failed"));
  soundPlay(ok ? SoundFx::ToggleOff : SoundFx::Error);
}

void deleteSelectedHistory() {
  if (s_historyCount == 0) return;
  const uint32_t now = nowMs();
  if ((int32_t)(now - s_historyDeleteArmUntil) >= 0) {
    s_historyDeleteArmUntil = now + 3000;
    setStatus("Tap DELETE again to confirm", 3000);
    soundPlay(SoundFx::Error);
    return;
  }
  s_historyDeleteArmUntil = 0;
  for (int i = s_historySel; i + 1 < s_historyCount; ++i) {
    s_history[i] = s_history[i + 1];
  }
  s_historyCount--;
  if (s_historySel >= s_historyCount) {
    s_historySel = std::max(0, (int)s_historyCount - 1);
  }
  disarmReceive();
  const bool ok = persistHistory(true);
  armReceive();
  setStatus(ok ? "History entry deleted" : "Delete save failed");
  soundPlay(ok ? SoundFx::ToggleOff : SoundFx::Error);
}

void clearHistory() {
  if (s_historyCount == 0) return;
  const uint32_t now = nowMs();
  if ((int32_t)(now - s_historyClearArmUntil) >= 0) {
    s_historyClearArmUntil = now + 3000;
    setStatus("Tap CLEAR again to confirm", 3000);
    soundPlay(SoundFx::Error);
    return;
  }
  s_historyClearArmUntil = 0;
  s_historyCount = 0;
  s_historySel = 0;
  disarmReceive();
  const bool ok = persistHistory(true);
  armReceive();
  setStatus(ok ? "History cleared" : "Clear save failed");
  soundPlay(ok ? SoundFx::ToggleOff : SoundFx::Error);
}

void adjustManualField(int delta) {
  switch (s_manualField) {
    case 0: {
      static const char* const kLabels[5] = {
          "Remote A", "Remote B", "Remote C", "Remote D", "RF433"};
      int idx = 4;
      for (int i = 0; i < 5; ++i) {
        if (recordName(s_draft) == kLabels[i]) idx = i;
      }
      idx = (idx + delta + 5) % 5;
      setRecordName(s_draft, kLabels[idx]);
      break;
    }
    case 3:
      s_draft.bits = (uint8_t)std::max(1, std::min(32, (int)s_draft.bits + delta));
      break;
    case 4:
      s_draft.protocol =
          (uint8_t)std::max(1, std::min(12, (int)s_draft.protocol + delta));
      break;
    case 5:
      s_draft.pulseUs =
          (uint16_t)std::max(50, std::min(2000, (int)s_draft.pulseUs + delta * 10));
      break;
    case 6:
      s_draft.repeat =
          (uint8_t)std::max(1, std::min(20, (int)s_draft.repeat + delta));
      break;
    default:
      setStatus("Tap selected code field to edit");
      break;
  }
  String error;
  if (!validateRecord(s_draft, error)) setStatus(error, 1800);
  s_dirty = true;
}

void editManualField() {
  String result;
  uint32_t parsed = 0;
  switch (s_manualField) {
    case 0:
      result = promptText("Profile name", "A/B/C/custom label, max 19",
                          recordName(s_draft), 19);
      if (result.length()) setRecordName(s_draft, result);
      break;
    case 1:
      result = promptText("Code decimal", "Example EV1527: 24-bit code",
                          String((unsigned long)s_draft.value), 10);
      if (result.length()) {
        if (parseUnsigned(result, 10, parsed)) s_draft.value = parsed;
        else setStatus("Invalid decimal code");
      }
      break;
    case 2:
      result = promptText("Code hex", "Hex digits, no 0x needed",
                          hexText(s_draft, false), 8, true);
      if (result.length()) {
        if (parseUnsigned(result, 16, parsed)) s_draft.value = parsed;
        else setStatus("Invalid hex code");
      }
      break;
    case 3:
      result = promptText("Bits", "1-32, EV1527 is 24", String(s_draft.bits), 2);
      if (result.length() && parseUnsigned(result, 10, parsed)) {
        s_draft.bits = (uint8_t)std::max(1ul, std::min(32ul, (unsigned long)parsed));
      }
      break;
    case 4:
      result = promptText("Protocol", "1-12, EV1527/PT2262 = 1",
                          String(s_draft.protocol), 2);
      if (result.length() && parseUnsigned(result, 10, parsed)) {
        s_draft.protocol = (uint8_t)std::max(1ul, std::min(12ul, (unsigned long)parsed));
      }
      break;
    case 5:
      result = promptText("Pulse us", "50-2000, EV1527 about 350",
                          String(s_draft.pulseUs), 4);
      if (result.length() && parseUnsigned(result, 10, parsed)) {
        s_draft.pulseUs = (uint16_t)std::max(50ul, std::min(2000ul, (unsigned long)parsed));
      }
      break;
    case 6:
      result = promptText("Repeat count", "1-20 frames per Send",
                          String(s_draft.repeat), 2);
      if (result.length() && parseUnsigned(result, 10, parsed)) {
        s_draft.repeat = (uint8_t)std::max(1ul, std::min(20ul, (unsigned long)parsed));
      }
      break;
  }
  String error;
  if (!validateRecord(s_draft, error)) setStatus(error, 2200);
  s_dirty = true;
}

// ---- UI -------------------------------------------------------------------
void setNavLabels() {
  switch (s_screen) {
    case Screen::Capture:
      setTouchNavLabels("Saved", "Hist", "Exit", "Send", "Diag");
      break;
    case Screen::Saved:
    case Screen::History:
      setTouchNavLabels("Back", "Next", "Exit", "Prev", "Send");
      break;
    case Screen::Manual:
      setTouchNavLabels("Back", "Next", "Exit", "Send", "Prev");
      break;
    case Screen::Diagnostics:
      setTouchNavLabels("Back", "Reset", "Exit", "Pin", "Pull");
      break;
  }
}

void drawHeader(const char* title, const String& subtitle) {
  drawStatusBar(readBatteryVoltage(), true);
  MortalUI::header(title, subtitle.c_str());
}

String activityLine() {
  const int level = digitalRead(s_activeRxPin) ? 1 : 0;
  return "RX GPIO" + String(s_activeRxPin) + "  L" + String(level) +
         "  Edges " + String((unsigned long)s_edgeCount) +
         "  " + String((unsigned long)s_edgeRate) + "/s";
}

void drawCaptureDynamic() {
  MortalUI::panel(8, 60, 224, 34, s_haveCurrent);
  const uint16_t bg = s_haveCurrent ? 0x0145 : MortalUI::PANEL;
  const String top = statusActive() ? s_status : s_decodeStatus;
  drawText(16, 66, fitText(top, 208), s_haveCurrent ? GREEN : UI_TEXT, bg, 1);
  drawText(16, 80, fitText(activityLine(), 208), UI_DIM_TEXT, bg, 1);
  const int barW = (int)std::min<uint32_t>(s_edgeRate, 240) * 208 / 240;
  tft.fillRect(16, 91, 208, 2, UI_LINE);
  if (barW > 0) tft.fillRect(16, 91, barW, 2, GREEN);
}

void drawCapture() {
  clearBody();
  drawHeader("RF433", "SWITCH 5 // 433.92 OOK // TX8 RX9");
  drawCaptureDynamic();

  MortalUI::panel(8, 100, 224, 102, s_haveCurrent);
  const uint16_t codeBg = s_haveCurrent ? 0x0145 : MortalUI::PANEL;
  if (s_haveCurrent) {
    drawText(16, 106, fitText(recordName(s_current), 208), MortalUI::CYAN,
             codeBg, 1);
    drawText(16, 120, String((unsigned long)s_current.value), GREEN,
             codeBg, 2);
    drawText(16, 142,
             hexText(s_current) + "  " + String(s_current.bits) + "b  P" +
                 String(s_current.protocol) + "  " +
                 String(s_current.pulseUs) + "us  x" +
                 String(s_currentRepeat),
             UI_TEXT, codeBg, 1);
    const int bits = s_current.bits;
    if (bits <= 24) {
      drawText(16, 158, binaryText(s_current, bits - 1, bits), UI_TEXT,
               codeBg, 1);
      drawText(16, 174, "Hold A/B/C: each button = new code", UI_DIM_TEXT,
               codeBg, 1);
    } else {
      drawText(16, 156, binaryText(s_current, bits - 1, 16), UI_TEXT,
               codeBg, 1);
      drawText(16, 170, binaryText(s_current, bits - 17, bits - 16), UI_TEXT,
               codeBg, 1);
    }
    drawText(16, 188, "Confidence repeats: " + String(s_currentRepeat),
             UI_DIM_TEXT, codeBg, 1);
  } else {
    drawText(16, 108, "Listening for fixed code...", GREEN, codeBg, 2);
    drawText(16, 134, "Only Switch 5 ON. Hold remote", UI_TEXT, codeBg, 1);
    drawText(16, 148, "A, B or C near the HAT.", UI_TEXT, codeBg, 1);
    drawText(16, 166, "Edges rise = signal reaches GPIO9.", UI_DIM_TEXT,
             codeBg, 1);
    drawText(16, 180, "No edges: check switch / Diag.", UI_DIM_TEXT,
             codeBg, 1);
  }

  drawButton(8, 208, 70, 36, "SEND", true, false, !s_haveCurrent);
  drawButton(85, 208, 70, 36, "SAVE", false, false, !s_haveCurrent);
  drawButton(162, 208, 70, 36, "CLEAR");
  drawButton(8, 250, 52, 36, "SAVED");
  drawButton(65, 250, 52, 36, "HIST");
  drawButton(122, 250, 52, 36, "MANUAL");
  drawButton(179, 250, 53, 36, "DIAG");
  redrawTouchButtonBar();
}

void drawRecordRow(const Record& rec, int y, bool selected, bool history) {
  MortalUI::panel(8, y, 224, 28, selected);
  const uint16_t bg = selected ? 0x0145 : MortalUI::PANEL;
  drawText(16, y + 4, fitText(recordName(rec), 104), selected ? GREEN : UI_TEXT, bg, 1);
  drawText(126, y + 4, hexText(rec), UI_TEXT, bg, 1);
  String meta = String(rec.bits) + "b P" + String(rec.protocol) + " " +
                String(rec.pulseUs) + "us";
  if (history) meta += " x" + String(rec.count);
  else meta += " r" + String(rec.repeat);
  drawText(16, y + 16, meta, UI_DIM_TEXT, bg, 1);
}

void drawSaved() {
  clearBody();
  drawHeader("RF433 SAVED",
             String(s_profileCount) + " profiles // " + s_storageStatus);
  if (s_profileCount == 0) {
    MortalUI::panel(8, 66, 224, 92, false);
    drawText(16, 78, "No saved profiles yet.", GREEN, MortalUI::PANEL, 2);
    drawText(16, 106, "Capture A/B/C, tap SAVE,", UI_TEXT, MortalUI::PANEL, 1);
    drawText(16, 120, "label it, then SAVE again.", UI_TEXT, MortalUI::PANEL, 1);
    drawText(16, 138, "Or tap NEW for manual entry.", UI_DIM_TEXT,
             MortalUI::PANEL, 1);
  } else {
    const int pageStart = (s_savedSel / kListPageSize) * kListPageSize;
    for (int row = 0; row < kListPageSize; ++row) {
      const int idx = pageStart + row;
      if (idx >= s_profileCount) break;
      drawRecordRow(s_profiles[idx], 60 + row * 30, idx == s_savedSel, false);
    }
    const Record& rec = s_profiles[s_savedSel];
    MortalUI::panel(8, 214, 224, 32, true);
    drawText(16, 220,
             String((unsigned long)rec.value) + "  " + hexText(rec),
             GREEN, 0x0145, 1);
    drawText(16, 233,
             statusActive() ? fitText(s_status, 208)
                            : "Tap row select. EDIT = rename/change.",
             UI_DIM_TEXT, 0x0145, 1);
  }
  drawButton(8, 252, 52, 34, "SEND", true, false, s_profileCount == 0);
  drawButton(65, 252, 52, 34, "EDIT", false, false, s_profileCount == 0);
  drawButton(122, 252, 52, 34,
             (int32_t)(nowMs() - s_savedDeleteArmUntil) < 0 ? "SURE?" : "DELETE",
             false, true, s_profileCount == 0);
  drawButton(179, 252, 53, 34, "NEW");
  redrawTouchButtonBar();
}

void drawHistory() {
  clearBody();
  drawHeader("RF433 HISTORY",
             String(s_historyCount) + " recent // " + s_storageStatus);
  if (s_historyCount == 0) {
    MortalUI::panel(8, 66, 224, 92, false);
    drawText(16, 78, "No captures yet.", GREEN, MortalUI::PANEL, 2);
    drawText(16, 106, "Hold A/B/C on Capture screen.", UI_TEXT,
             MortalUI::PANEL, 1);
    drawText(16, 124, "Same code dedupes + count rises.", UI_DIM_TEXT,
             MortalUI::PANEL, 1);
  } else {
    const int pageStart = (s_historySel / kListPageSize) * kListPageSize;
    for (int row = 0; row < kListPageSize; ++row) {
      const int idx = pageStart + row;
      if (idx >= s_historyCount) break;
      drawRecordRow(s_history[idx], 60 + row * 30, idx == s_historySel, true);
    }
    const Record& rec = s_history[s_historySel];
    MortalUI::panel(8, 214, 224, 32, true);
    drawText(16, 220,
             String((unsigned long)rec.value) + "  " + hexText(rec) +
                 "  seen x" + String(rec.count),
             GREEN, 0x0145, 1);
    drawText(16, 233,
             statusActive() ? fitText(s_status, 208)
                            : "SEND, SAVE as profile, or DELETE.",
             UI_DIM_TEXT, 0x0145, 1);
  }
  drawButton(8, 252, 52, 34, "SEND", true, false, s_historyCount == 0);
  drawButton(65, 252, 52, 34, "SAVE", false, false, s_historyCount == 0);
  drawButton(122, 252, 52, 34,
             (int32_t)(nowMs() - s_historyDeleteArmUntil) < 0 ? "SURE?" : "DELETE",
             false, true, s_historyCount == 0);
  drawButton(179, 252, 53, 34,
             (int32_t)(nowMs() - s_historyClearArmUntil) < 0 ? "SURE?" : "CLEAR",
             false, true, s_historyCount == 0);
  redrawTouchButtonBar();
}

String manualFieldValue(uint8_t field) {
  switch (field) {
    case 0: return recordName(s_draft);
    case 1: return String((unsigned long)s_draft.value);
    case 2: return hexText(s_draft);
    case 3: return String(s_draft.bits) + " bits";
    case 4: return "Protocol " + String(s_draft.protocol);
    case 5: return String(s_draft.pulseUs) + " us";
    case 6: return "x" + String(s_draft.repeat);
    default: return "";
  }
}

void drawManual() {
  clearBody();
  drawHeader(s_editingProfile >= 0 ? "EDIT PROFILE" : "MANUAL CODE",
             statusActive() ? fitText(s_status, 210)
                            : "Tap field, tap again to edit");
  static const char* const kLabels[7] = {
      "Name", "Code DEC", "Code HEX", "Bits", "Protocol", "Pulse", "Repeat"};
  for (uint8_t i = 0; i < 7; ++i) {
    const int y = 58 + i * 27;
    const bool selected = i == s_manualField;
    MortalUI::panel(8, y, 224, 25, selected);
    const uint16_t bg = selected ? 0x0145 : MortalUI::PANEL;
    drawText(16, y + 7, kLabels[i], selected ? GREEN : UI_DIM_TEXT, bg, 1);
    String value = fitText(manualFieldValue(i), i == 0 ? 100 : 126);
    const int valueX = 224 - (int)tft.textWidth(value);
    drawText(valueX, y + 7, value, UI_TEXT, bg, 1);
    if (i == 0) {
      drawText(58, y + 7, "A B C", MortalUI::CYAN, bg, 1);
    }
  }
  drawButton(8, 250, 52, 36, "BACK");
  drawButton(65, 250, 52, 36, "-");
  drawButton(122, 250, 52, 36, "+");
  drawButton(179, 250, 53, 36, "SAVE", true);
  redrawTouchButtonBar();
}

void drawDiagnosticsDynamic() {
  MortalUI::panel(8, 60, 224, 150, false);
  const int level = digitalRead(s_activeRxPin) ? 1 : 0;
  const uint32_t idleMs = s_lastEdgeMs ? nowMs() - s_lastEdgeMs : 0;
  String lines[11];
  lines[0] = "Switch: 5 ON only";
  lines[1] = "RX GPIO" + String(s_activeRxPin) +
             (s_activeRxPin == kRxPin ? "  TX GPIO8 PD" : "  TEST PIN");
  lines[2] = String("Pull: ") + (s_internalPullup ? "internal" : "board") +
             "  Level " + String(level) + "  Idle " + String(idleMs) + "ms";
  lines[3] = "Edges " + String((unsigned long)s_edgeCount) + "  " +
             String((unsigned long)s_edgeRate) + "/s  Ovf " +
             String((unsigned long)s_overflowCount);
  lines[4] = "Glitches filtered " + String((unsigned long)s_glitchCount);
  lines[5] = "Sync gaps " + String((unsigned long)s_syncCount) +
             "  Segment " + String(s_lastSegmentLen);
  lines[6] = "Frames OK " + String((unsigned long)s_framesOk) +
             "  Fail " + String((unsigned long)s_framesFailed);
  lines[7] = "Pulse min/max " + String(s_minPulseUs) + "/" +
             String(s_maxPulseUs) + " us";
  lines[8] = "State: " + s_decodeStatus;
  lines[9] = "Last fail: " + s_lastFailReason;
  lines[10] = "Storage: " + s_storageStatus;
  for (int i = 0; i < 11; ++i) {
    drawText(16, 66 + i * 13, fitText(lines[i], 208),
             i == 8 ? GREEN : UI_TEXT, MortalUI::PANEL, 1);
  }
}

void drawDiagnostics() {
  clearBody();
  drawHeader("RF433 DIAG", "NO EDGES vs NO DECODE");
  drawDiagnosticsDynamic();
  drawButton(8, 216, 52, 34, "RESET");
  drawButton(65, 216, 52, 34, s_activeRxPin == kRxPin ? "PIN 8" : "PIN 9");
  drawButton(122, 216, 52, 34, "PULL");
  drawButton(179, 216, 53, 34, "BACK");
  MortalUI::panel(8, 254, 224, 32, false);
  drawText(16, 259, "No edges: switch/power/pin.", UI_DIM_TEXT,
           MortalUI::PANEL, 1);
  drawText(16, 272, "Edges/no decode: timing/noise.", UI_DIM_TEXT,
           MortalUI::PANEL, 1);
  redrawTouchButtonBar();
}

void drawScreen() {
  switch (s_screen) {
    case Screen::Capture: drawCapture(); break;
    case Screen::Saved: drawSaved(); break;
    case Screen::History: drawHistory(); break;
    case Screen::Manual: drawManual(); break;
    case Screen::Diagnostics: drawDiagnostics(); break;
  }
  s_dirty = false;
  s_lastDynamicDrawMs = nowMs();
}

void drawDynamic() {
  if (s_screen == Screen::Capture) drawCaptureDynamic();
  else if (s_screen == Screen::Diagnostics) drawDiagnosticsDynamic();
  else return;
  s_lastDynamicDrawMs = nowMs();
}

// ---- Input ----------------------------------------------------------------
void selectSavedDelta(int delta) {
  if (s_profileCount == 0) return;
  s_savedSel = (s_savedSel + delta + s_profileCount) % s_profileCount;
  s_savedDeleteArmUntil = 0;
  s_dirty = true;
}

void selectHistoryDelta(int delta) {
  if (s_historyCount == 0) return;
  s_historySel = (s_historySel + delta + s_historyCount) % s_historyCount;
  s_historyDeleteArmUntil = 0;
  s_historyClearArmUntil = 0;
  s_dirty = true;
}

void handleContentTouch(int x, int y) {
  switch (s_screen) {
    case Screen::Capture:
      if (hitRect(x, y, 8, 208, 70, 36)) {
        if (s_haveCurrent) sendRecord(s_current, recordName(s_current).c_str());
      } else if (hitRect(x, y, 85, 208, 70, 36)) {
        if (s_haveCurrent) openManual(s_current, -1);
      } else if (hitRect(x, y, 162, 208, 70, 36)) {
        s_haveCurrent = false;
        s_currentRepeat = 0;
        setStatus("Current cleared - listening");
        soundPlay(SoundFx::ToggleOff);
      } else if (hitRect(x, y, 8, 250, 52, 36)) {
        disarmReceive();
        refreshStorageFromSd(true);
        armReceive();
        goScreen(Screen::Saved);
      } else if (hitRect(x, y, 65, 250, 52, 36)) {
        disarmReceive();
        refreshStorageFromSd(true);
        armReceive();
        goScreen(Screen::History);
      } else if (hitRect(x, y, 122, 250, 52, 36)) {
        openManual(makeDefaultDraft(), -1);
      } else if (hitRect(x, y, 179, 250, 53, 36)) {
        goScreen(Screen::Diagnostics);
        soundPlay(SoundFx::Detect);
      }
      break;

    case Screen::Saved: {
      if (y >= 60 && y < 210 && x >= 8 && x < 232) {
        const int row = (y - 60) / 30;
        const int pageStart = (s_savedSel / kListPageSize) * kListPageSize;
        const int idx = pageStart + row;
        if (idx < s_profileCount) {
          s_savedSel = idx;
          s_savedDeleteArmUntil = 0;
          soundPlay(SoundFx::Move);
          s_dirty = true;
        }
      } else if (hitRect(x, y, 8, 252, 52, 34)) {
        if (s_profileCount) {
          sendRecord(s_profiles[s_savedSel],
                     recordName(s_profiles[s_savedSel]).c_str());
        }
      } else if (hitRect(x, y, 65, 252, 52, 34)) {
        if (s_profileCount) openManual(s_profiles[s_savedSel], s_savedSel);
      } else if (hitRect(x, y, 122, 252, 52, 34)) {
        deleteSelectedProfile();
      } else if (hitRect(x, y, 179, 252, 53, 34)) {
        openManual(makeDefaultDraft(), -1);
      }
      break;
    }

    case Screen::History: {
      if (y >= 60 && y < 210 && x >= 8 && x < 232) {
        const int row = (y - 60) / 30;
        const int pageStart = (s_historySel / kListPageSize) * kListPageSize;
        const int idx = pageStart + row;
        if (idx < s_historyCount) {
          s_historySel = idx;
          s_historyDeleteArmUntil = 0;
          s_historyClearArmUntil = 0;
          soundPlay(SoundFx::Move);
          s_dirty = true;
        }
      } else if (hitRect(x, y, 8, 252, 52, 34)) {
        if (s_historyCount) {
          sendRecord(s_history[s_historySel],
                     recordName(s_history[s_historySel]).c_str());
        }
      } else if (hitRect(x, y, 65, 252, 52, 34)) {
        if (s_historyCount) openManual(s_history[s_historySel], -1);
      } else if (hitRect(x, y, 122, 252, 52, 34)) {
        deleteSelectedHistory();
      } else if (hitRect(x, y, 179, 252, 53, 34)) {
        clearHistory();
      }
      break;
    }

    case Screen::Manual: {
      if (y >= 58 && y < 58 + 7 * 27 && x >= 8 && x < 232) {
        const uint8_t field = (uint8_t)((y - 58) / 27);
        if (field == 0 && x >= 55 && x < 100) {
          const int labelIdx = std::min(2, std::max(0, (x - 55) / 15));
          setRecordName(s_draft, String("Remote ") + char('A' + labelIdx));
          s_manualField = 0;
          soundPlay(SoundFx::Move);
          s_dirty = true;
        } else if (field == s_manualField) {
          editManualField();
        } else {
          s_manualField = field;
          soundPlay(SoundFx::Move);
          s_dirty = true;
        }
      } else if (hitRect(x, y, 8, 250, 52, 36)) {
        goScreen(s_editingProfile >= 0 ? Screen::Saved : Screen::Capture);
      } else if (hitRect(x, y, 65, 250, 52, 36)) {
        adjustManualField(-1);
      } else if (hitRect(x, y, 122, 250, 52, 36)) {
        adjustManualField(1);
      } else if (hitRect(x, y, 179, 250, 53, 36)) {
        saveDraftProfile();
      }
      break;
    }

    case Screen::Diagnostics:
      if (hitRect(x, y, 8, 216, 52, 34)) {
        resetDiagnostics();
      } else if (hitRect(x, y, 65, 216, 52, 34)) {
        s_activeRxPin = (s_activeRxPin == kRxPin) ? kTxPin : kRxPin;
        armReceive();
        setStatus(s_activeRxPin == kRxPin ? "RX restored GPIO9"
                                          : "TEST RX GPIO8 - hold remote");
        soundPlay(SoundFx::Detect);
      } else if (hitRect(x, y, 122, 216, 52, 34)) {
        s_internalPullup = !s_internalPullup;
        armReceive();
        setStatus(s_internalPullup ? "Internal pull-up ON"
                                   : "Board pull-up only");
        soundPlay(SoundFx::ToggleOn);
      } else if (hitRect(x, y, 179, 216, 53, 34)) {
        goScreen(Screen::Capture);
      }
      break;
  }
  s_dirty = true;
}

void pollContentTouch() {
  if (nowMs() - s_lastTouchPollMs < 25) return;
  s_lastTouchPollMs = nowMs();
  int x = 0, y = 0;
  const bool down = readTouchXY(x, y);
  if (!down) {
    s_contentTouchDown = false;
    return;
  }
  if (s_contentTouchDown || y >= contentBottom()) return;
  s_contentTouchDown = true;
  handleContentTouch(x, y);
}

void handleNav(bool left, bool down, bool up, bool right) {
  if (!left && !down && !up && !right) return;
  switch (s_screen) {
    case Screen::Capture:
      if (left) {
        disarmReceive();
        refreshStorageFromSd(true);
        armReceive();
        goScreen(Screen::Saved);
      } else if (down) {
        disarmReceive();
        refreshStorageFromSd(true);
        armReceive();
        goScreen(Screen::History);
      } else if (up) {
        if (s_haveCurrent) sendRecord(s_current, recordName(s_current).c_str());
        else {
          setStatus("No capture to send yet");
          soundPlay(SoundFx::Error);
        }
      } else if (right) {
        goScreen(Screen::Diagnostics);
      }
      break;
    case Screen::Saved:
      if (left) goScreen(Screen::Capture);
      else if (down) selectSavedDelta(1);
      else if (up) selectSavedDelta(-1);
      else if (right && s_profileCount) {
        sendRecord(s_profiles[s_savedSel],
                   recordName(s_profiles[s_savedSel]).c_str());
      }
      break;
    case Screen::History:
      if (left) goScreen(Screen::Capture);
      else if (down) selectHistoryDelta(1);
      else if (up) selectHistoryDelta(-1);
      else if (right && s_historyCount) {
        sendRecord(s_history[s_historySel],
                   recordName(s_history[s_historySel]).c_str());
      }
      break;
    case Screen::Manual:
      if (left) goScreen(s_editingProfile >= 0 ? Screen::Saved : Screen::Capture);
      else if (down) {
        s_manualField = (s_manualField + 1) % 7;
        s_dirty = true;
      } else if (up) {
        sendRecord(s_draft, recordName(s_draft).c_str());
      } else if (right) {
        s_manualField = (s_manualField + 6) % 7;
        s_dirty = true;
      }
      break;
    case Screen::Diagnostics:
      if (left) goScreen(Screen::Capture);
      else if (down) resetDiagnostics();
      else if (up) {
        s_activeRxPin = (s_activeRxPin == kRxPin) ? kTxPin : kRxPin;
        armReceive();
        setStatus(s_activeRxPin == kRxPin ? "RX restored GPIO9"
                                          : "TEST RX GPIO8 - hold remote");
      } else if (right) {
        s_internalPullup = !s_internalPullup;
        armReceive();
        setStatus(s_internalPullup ? "Internal pull-up ON"
                                   : "Board pull-up only");
      }
      break;
  }
  s_dirty = true;
}

}  // namespace

void setup() {
  pauseBackgroundRadioTasks();
  setTouchButtonInputEnabled(true);
  s_screen = Screen::Capture;
  s_haveCurrent = false;
  s_currentRepeat = 0;
  s_activeRxPin = kRxPin;
  s_internalPullup = false;
  s_savedSel = 0;
  s_historySel = 0;
  s_savedDeleteArmUntil = 0;
  s_historyDeleteArmUntil = 0;
  s_historyClearArmUntil = 0;
  s_contentTouchDown = false;
  resetDiagnostics(false);
  setStatus("Switch 5 ON - listening", 3200);
  loadStorageInitial();
  setNavLabels();
  s_dirty = true;
  drawScreen();  // TFT/touch first, RX ISR armed last.
  yield();
  delay(10);
  armReceive();
  soundPlay(SoundFx::ScanStart);
}

void loop() {
  if (feature_exit_requested) return;
  maintainTouchNavBar();
  pollReceiver();

  const bool left = isTouchNavButtonPressedEdge(BTN_LEFT);
  const bool down = isTouchNavButtonPressedEdge(BTN_DOWN);
  const bool center = isTouchNavButtonPressedEdge(BTN_SELECT);
  const bool up = isTouchNavButtonPressedEdge(BTN_UP);
  const bool right = isTouchNavButtonPressedEdge(BTN_RIGHT);
  if (center) {
    feature_exit_requested = true;
    return;
  }
  handleNav(left, down, up, right);
  if (!feature_exit_requested) pollContentTouch();

  if ((s_savedDeleteArmUntil && (int32_t)(nowMs() - s_savedDeleteArmUntil) >= 0) ||
      (s_historyDeleteArmUntil && (int32_t)(nowMs() - s_historyDeleteArmUntil) >= 0) ||
      (s_historyClearArmUntil && (int32_t)(nowMs() - s_historyClearArmUntil) >= 0)) {
    s_savedDeleteArmUntil = 0;
    s_historyDeleteArmUntil = 0;
    s_historyClearArmUntil = 0;
    s_dirty = true;
  }
  if (s_dirty) {
    drawScreen();
  } else if ((s_screen == Screen::Capture ||
              s_screen == Screen::Diagnostics) &&
             nowMs() - s_lastDynamicDrawMs >= 200) {
    drawDynamic();
  }
  delay(5);  // Feed idle/task watchdog; ISR keeps capturing.
}

void exit() {
  disarmReceive();
  if (s_historyDirty) persistHistory(false);
  s_tx.disableTransmit();
  gpio_reset_pin((gpio_num_t)kTxPin);
  gpio_reset_pin((gpio_num_t)kRxPin);
  pinMode(kTxPin, INPUT);    // GPIO8 shared module pin
  pinMode(kRxPin, OUTPUT);   // GPIO9 = module CS/SDA idle-high
  digitalWrite(kRxPin, HIGH);
  s_activeRxPin = kRxPin;
}

}  // namespace Rf433
