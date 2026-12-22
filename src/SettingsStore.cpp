#include <ArduinoJson.h>
#include <Preferences.h>
#include <SD.h>
#include "SettingsStore.h"
#include "utils.h"


static AppSettings g_settings;
static bool g_touchCalibrated = false;
bool settingsTouchCalibrated() { return g_touchCalibrated; }
void settingsMarkTouchCalibrated() { g_touchCalibrated = true; }
AppSettings& settings() { return g_settings; }

static const AccentOption kAccentPresets[] = {
  // Mark 1.25: no duplicate Matrix. All match dark Matrix-green UI;
  // index 1 stays Matrix so saved settings keep his default.
  {"Lime",   0x87E0},
  {"Matrix", 0x07E1},
  {"Emerald",0x05E8},
  {"Mint",   0x07F2},
  {"Cyan",   0x07FF},
  {"Teal",   0x05F5},
  {"Neon",   0x47F9},
};

uint8_t accentPresetClamp(uint8_t preset) {
  if (preset >= ACCENT_PRESET_COUNT) return 1; // Matrix
  return preset;
}

uint16_t accentColor565(uint8_t preset) {
  return kAccentPresets[accentPresetClamp(preset)].color565;
}

const char* accentPresetName(uint8_t preset) {
  return kAccentPresets[accentPresetClamp(preset)].name;
}

const char* settingsBoardProfileId() {
  return TOUCH_PROFILE_ID;
}

bool settingsTouchCalValid(uint16_t xMin, uint16_t xMax,
                          uint16_t yMin, uint16_t yMax) {
#if defined(BOARD_NM_CYD_C5)
  // Mark 1.19: fields are Bruce CYD28 parameters x0/x1 (Y-cmd),
  // y0/y1 (X-cmd). Bruce validTouchCalibration only requires
  // non-zero/unequal; we add a sanity span so a centre-garbage
  // calibration (1.16/1.17 span ~40) can never be stored/loaded.
  if (xMin < 50 || xMax > 4050 || yMin < 50 || yMax > 4050) return false;
  if (xMax <= xMin || yMax <= yMin) return false;
  const int dx = (int)xMax - (int)xMin;
  const int dy = (int)yMax - (int)yMin;
  if (dx < 1000 || dx > 3900 || dy < 1000 || dy > 3900) return false;
  return true;
#else
  if (xMin > 4095 || xMax > 4095 || yMin > 4095 || yMax > 4095) return false;
  int dx = (int)xMax - (int)xMin; if (dx < 0) dx = -dx;
  int dy = (int)yMax - (int)yMin; if (dy < 0) dy = -dy;
  return dx >= 1500 && dy >= 1500;
#endif
}

void settingsApplyBoardTouchDefaults() {
  auto& s = g_settings;
  s.touchXMin = TOUCH_X_MIN;
  s.touchXMax = TOUCH_X_MAX;
  s.touchYMin = TOUCH_Y_MIN;
  s.touchYMax = TOUCH_Y_MAX;
}

static bool settingsTouchSavedForBoard(const StaticJsonDocument<512>& doc) {
  JsonObjectConst touch = doc["touch"];
  if (touch.isNull()) {
    return false;
  }
  if (!touch["xMin"].is<uint16_t>() || !touch["xMax"].is<uint16_t>() ||
      !touch["yMin"].is<uint16_t>() || !touch["yMax"].is<uint16_t>()) {
    return false;
  }
  const char* savedBoard = doc["board"] | "";
  /* Mark 1.12: only an explicitly completed calibration for THIS profile
   * counts. Defaults saved by any other settingsSave, legacy files with
   * no/old board id, and pre-1.12 files must trigger first-boot calib. */
  if (!(doc["touchCalibrated"] | false)) return false;
  if (strcmp(savedBoard, TOUCH_PROFILE_ID) != 0) return false;
  /* Mark 1.13: reject degenerate saved ranges, fall back to defaults. */
  return settingsTouchCalValid(touch["xMin"], touch["xMax"],
                               touch["yMin"], touch["yMax"]);
}

static bool sd_mounted = false;
static bool mountSD() {

  if (sd_mounted) {
    if (SD.cardType() != CARD_NONE) return true;
    sd_mounted = false;
  }

  sd_mounted = isSDCardAvailable();
  return sd_mounted;
}

static bool ensureDir(const char* dirPath) {
  if (!mountSD()) return false;
  if (!SD.exists(dirPath)) {
    if (SD.mkdir(dirPath)) return true;

    if (dirPath && dirPath[0] == '/') {
      return SD.mkdir(dirPath + 1);
    }
    return false;
  }
  return true;
}


/* NVS backup mirror (Mark 1 port): settings + touch calibration survive
 * without SD / with a swapped SD. SD /config/settings.json stays primary
 * when present; NVS is written on every save and after every SD load. */
static bool settingsSaveNvs() {
  Preferences prefs;
  if (!prefs.begin("esp32div", false)) return false;
  auto& s = g_settings;
  prefs.putString("board", TOUCH_PROFILE_ID);
  prefs.putUChar("schema", 3); // Mark 1.25 accent table
  prefs.putUChar("brightness", s.brightness);
  prefs.putUChar("theme", (uint8_t)s.theme);
  prefs.putUChar("accent", s.accentColor);
  prefs.putBool("neopixel", s.neopixelEnabled);
  prefs.putUChar("neoBright", s.neopixelBrightness);
  prefs.putBool("speaker", s.speakerEnabled);
  prefs.putBool("autoWifi", s.autoWifiScan);
  prefs.putBool("autoBle", s.autoBleScan);
  prefs.putUShort("txMin", s.touchXMin);
  prefs.putUShort("txMax", s.touchXMax);
  prefs.putUShort("tyMin", s.touchYMin);
  prefs.putUShort("tyMax", s.touchYMax);
  prefs.putBool("tcal", g_touchCalibrated);
  prefs.end();
  return true;
}

static bool settingsLoadNvs() {
  Preferences prefs;
  if (!prefs.begin("esp32div", true)) return false;
  if (!prefs.isKey("brightness")) {
    prefs.end();
    // Mark 1.22 schema v2 migration (fresh NVS): Matrix green defaults.
    g_settings.theme = Theme::Dark;
    g_settings.accentColor = 1;
    settingsSaveNvs();
    return false;
  }
  const bool migrateV2 = prefs.getUChar("schema", 0) < 3; // Mark 1.25: accent indices remapped -> Matrix once
  auto& s = g_settings;
  s.brightness      = prefs.getUChar("brightness", s.brightness);
  s.theme = Theme::Dark; // Mark 1.24 ignore stored theme
  s.accentColor     = accentPresetClamp(prefs.getUChar("accent", s.accentColor));
  s.neopixelEnabled = prefs.getBool("neopixel", s.neopixelEnabled);
  s.neopixelBrightness = prefs.getUChar("neoBright", s.neopixelBrightness); if (s.neopixelBrightness > 64) s.neopixelBrightness = 64;
  s.speakerEnabled  = prefs.getBool("speaker", s.speakerEnabled);
  s.autoWifiScan    = prefs.getBool("autoWifi", s.autoWifiScan);
  s.autoBleScan     = prefs.getBool("autoBle", s.autoBleScan);
  if (prefs.getString("board", "") == TOUCH_PROFILE_ID &&
      prefs.getBool("tcal", false)) {
    uint16_t x0 = prefs.getUShort("txMin", s.touchXMin);
    uint16_t x1 = prefs.getUShort("txMax", s.touchXMax);
    uint16_t y0 = prefs.getUShort("tyMin", s.touchYMin);
    uint16_t y1 = prefs.getUShort("tyMax", s.touchYMax);
    if (settingsTouchCalValid(x0, x1, y0, y1)) {
      s.touchXMin = x0; s.touchXMax = x1;
      s.touchYMin = y0; s.touchYMax = y1;
      g_touchCalibrated = true;
    } else {
      Serial.printf("[touch] NVS cal rejected X:[%u..%u] Y:[%u..%u], defaults\n",
                    x0, x1, y0, y1);
      settingsApplyBoardTouchDefaults();
    }
  }
  prefs.end();
  if (migrateV2) {
    // Mark 1.22 one-time migration: force Dark + Green accent, persist.
    s.theme = Theme::Dark;
    s.accentColor = 1;
    settingsSaveNvs();
  }
  return true;
}

/* If SD settings are stale/uncalibrated but NVS holds a completed
 * calibration for this profile, keep it (and don't let the SD-primary
 * sync below overwrite it with defaults). */
static bool settingsLoadNvsTouchCalibrated() {
  Preferences prefs;
  if (!prefs.begin("esp32div", true)) return false;
  bool ok = prefs.getString("board", "") == TOUCH_PROFILE_ID &&
            prefs.getBool("tcal", false);
  if (ok) {
    auto& s = g_settings;
    uint16_t x0 = prefs.getUShort("txMin", s.touchXMin);
    uint16_t x1 = prefs.getUShort("txMax", s.touchXMax);
    uint16_t y0 = prefs.getUShort("tyMin", s.touchYMin);
    uint16_t y1 = prefs.getUShort("tyMax", s.touchYMax);
    if (settingsTouchCalValid(x0, x1, y0, y1)) {
      s.touchXMin = x0; s.touchXMax = x1;
      s.touchYMin = y0; s.touchYMax = y1;
      g_touchCalibrated = true;
    } else {
      Serial.printf("[touch] NVS cal rejected X:[%u..%u] Y:[%u..%u], defaults\n",
                    x0, x1, y0, y1);
      settingsApplyBoardTouchDefaults();
    }
  }
  prefs.end();
  return ok;
}

void settingsLoadSpeakerEarly() {
  // Mark 1.32: also brightness/auto-scan so boot can ramp to the real
  // target (capped) instead of hardcoded 160 then an instant step.
  Preferences prefs;
  if (!prefs.begin("esp32div", true)) return;
  g_settings.speakerEnabled = prefs.getBool("speaker", g_settings.speakerEnabled);
  g_settings.brightness = prefs.getUChar("brightness", g_settings.brightness);
  g_settings.autoWifiScan = prefs.getBool("autoWifi", g_settings.autoWifiScan);
  g_settings.autoBleScan = prefs.getBool("autoBle", g_settings.autoBleScan);
  g_settings.neopixelEnabled = prefs.getBool("neopixel", g_settings.neopixelEnabled);
  prefs.end();
}

bool settingsLoad() {
  g_touchCalibrated = false;
  settingsApplyBoardTouchDefaults();
#if !defined(BOARD_NM_CYD_C5)
  sdRetryMount(); // NM-CYD-C5: boot SD attempt already bounded in initSDCard
#endif
  if (!mountSD()) return settingsLoadNvs(); // no SD: NVS mirror
  if (!SD.exists(SETTINGS_PATH)) return settingsLoadNvs();

  File f = SD.open(SETTINGS_PATH, FILE_READ);
  if (!f) return settingsLoadNvs(); // Mark 1.22: SD open fail -> NVS fallback

  StaticJsonDocument<512> doc;
  DeserializationError err = deserializeJson(doc, f);
  f.close();
  if (err) return settingsLoadNvs();

  auto& s = g_settings;
  const bool migrateV2 = (doc["schema"] | 0) < 3;
  s.brightness      = doc["brightness"]      | s.brightness;
  s.theme = Theme::Dark; // Mark 1.24 ignore stored theme
  s.accentColor     = accentPresetClamp(doc["accentColor"] | s.accentColor);
  s.neopixelEnabled = doc["neopixelEnabled"] | s.neopixelEnabled;
  s.neopixelBrightness = doc["neopixelBrightness"] | s.neopixelBrightness; if (s.neopixelBrightness > 64) s.neopixelBrightness = 64;

  s.speakerEnabled  = doc["speakerEnabled"]  | s.speakerEnabled;
  s.autoWifiScan    = doc["autoWifiScan"]    | s.autoWifiScan;
  s.autoBleScan     = doc["autoBleScan"]     | s.autoBleScan;

  if (s.autoWifiScan != s.autoBleScan) {
    bool en = (s.autoWifiScan || s.autoBleScan);
    s.autoWifiScan = en;
    s.autoBleScan  = en;
  }

  if (settingsTouchSavedForBoard(doc)) {
    JsonObjectConst touch = doc["touch"];
    s.touchXMin = touch["xMin"] | s.touchXMin;
    s.touchXMax = touch["xMax"] | s.touchXMax;
    s.touchYMin = touch["yMin"] | s.touchYMin;
    s.touchYMax = touch["yMax"] | s.touchYMax;
    g_touchCalibrated = true;
  } else if (!settingsLoadNvsTouchCalibrated()) {
    settingsApplyBoardTouchDefaults();
  }

  if (migrateV2) {
    // Mark 1.22 one-time migration: force Dark + Green accent, rewrite
    // SD JSON + NVS with schema=2 so it never re-fires.
    s.theme = Theme::Dark;
    s.accentColor = 1;
    settingsSave();
  } else {
    settingsSaveNvs(); // keep NVS mirror in sync with SD primary
  }
  return true;
}

bool settingsSave() {
  const bool nvsOk = settingsSaveNvs(); // always mirror, SD or not
  sdRetryMount();

  if (!ensureDir("/config")) {
    sd_mounted = false;
    if (!ensureDir("/config")) return nvsOk;
  }

  File f = SD.open(SETTINGS_PATH, FILE_WRITE);
  if (!f) {
    sd_mounted = false;
    if (!mountSD()) return nvsOk;
    f = SD.open(SETTINGS_PATH, FILE_WRITE);
    if (!f) return nvsOk;
  }

  auto& s = g_settings;
  StaticJsonDocument<512> doc;
  doc["board"]           = TOUCH_PROFILE_ID;
  doc["schema"]          = 3; // Mark 1.25
  doc["touchCalibrated"] = g_touchCalibrated;
  doc["brightness"]      = s.brightness;
  doc["theme"]           = (uint8_t)s.theme;
  doc["accentColor"]     = s.accentColor;
  doc["neopixelEnabled"] = s.neopixelEnabled;
  doc["neopixelBrightness"] = s.neopixelBrightness;

  doc["speakerEnabled"]  = s.speakerEnabled;
  doc["autoWifiScan"]    = s.autoWifiScan;
  doc["autoBleScan"]     = s.autoBleScan;

  JsonObject t = doc.createNestedObject("touch");
  t["xMin"] = s.touchXMin;
  t["xMax"] = s.touchXMax;
  t["yMin"] = s.touchYMin;
  t["yMax"] = s.touchYMax;

  bool ok = serializeJson(doc, f) > 0;
  f.close();
  return ok || nvsOk;
}
