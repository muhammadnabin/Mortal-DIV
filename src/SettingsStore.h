#pragma once

#include <Arduino.h>
#include "shared.h"

#ifndef SETTINGS_PATH
#define SETTINGS_PATH "/config/settings.json"
#endif
#ifndef SETTINGS_EXPORT_PATH
#define SETTINGS_EXPORT_PATH "/config/settings-export.json"
#endif

struct AppSettings {

  uint8_t  brightness = BKL_LEVEL_MED;
  Theme    theme      = Theme::Dark;
  uint8_t  accentColor = 1; // Mark 1.22: Green preset default

  bool     neopixelEnabled = false;
  uint8_t  neopixelBrightness = 32; // Mark 1.21, cap 64

  bool     speakerEnabled  = true; // Mark 1.25 beep on/off
  uint8_t  volumePercent   = 80;   // buzzer volume slider, default 80%
  bool     autoWifiScan    = true;
  bool     autoBleScan     = true;

  uint16_t touchXMin = TOUCH_X_MIN;
  uint16_t touchXMax = TOUCH_X_MAX;
  uint16_t touchYMin = TOUCH_Y_MIN;
  uint16_t touchYMax = TOUCH_Y_MAX;

};

struct AccentOption {
  const char* name;
  uint16_t color565;
};

constexpr uint8_t ACCENT_PRESET_COUNT = 7;

AppSettings& settings();
uint8_t accentPresetClamp(uint8_t preset);
uint16_t accentColor565(uint8_t preset);
const char* accentPresetName(uint8_t preset);

const char* settingsBoardProfileId();
void settingsApplyBoardTouchDefaults();
bool settingsLoad();
/* Mark 1.26: read only the speaker flag from the NVS mirror, before
 * SD/settings load, so the boot-skull sound respects the toggle. */
void settingsLoadSpeakerEarly();
bool settingsSave();
/* SD backup: export current settings to SETTINGS_EXPORT_PATH;
 * import validates the whole file before applying anything. */
bool settingsExportToSd();
bool settingsImportFromSd();
/* Saved OTA Wi-Fi (NVS only; password never exported to SD). */
bool settingsLoadWifi(char* ssid,size_t ssidLen,char* pass,size_t passLen);
bool settingsSaveWifi(const char* ssid,const char* pass);
void settingsClearWifi();
/* Mark 1.12 first-boot calibration: true only if a user calibration was
 * completed and saved for the current TOUCH_PROFILE_ID (explicit flag in
 * SD JSON + NVS, so a plain settings save of defaults never counts). */
bool settingsTouchCalibrated();
void settingsMarkTouchCalibrated();
/* Mark 1.15: NM-CYD-C5 calibration must stay plausible vs the proven
 * Bruce defaults: endpoints 100..4000, span 2500..3900, and direction
 * matching defaults (X and Y both increase right/down post-rotation).
 * Saturated/inverted results (Mark 1.14 photo X/Y [4095..0]) are
 * rejected and Bruce defaults restored. Other boards keep the loose
 * Mark 1.13 span check. */
bool settingsTouchCalValid(uint16_t xMin, uint16_t xMax,
                          uint16_t yMin, uint16_t yMax);
