#include "SettingsStore.h"
#include "Touchscreen.h"
#include <TFT_eSPI.h>
#if defined(BOARD_NM_CYD_C5)
#include "CYD28_TouchscreenR.h" // Mark 1.19: Bruce proven driver, verbatim
#endif

extern TFT_eSPI tft;

/* Mark 1.9: lazify reverted (see ESP32-DIV.ino) — plain globals again. */
#if defined(BOARD_CYD) || defined(BOARD_ESP32_DIV_V1)
// Dedicated VSPI bus for XPT2046 — must not share HSPI with TFT_eSPI on classic ESP32.
#define TOUCH_SPI_BUS VSPI
#elif defined(BOARD_NM_CYD_C5)
// Touch shares the display SPI bus (TOUCH_SHARES_TFT_SPI); this object is
// never begun. HSPI=1 is not a GPSPI bus on ESP32-C5 (FSPI=0 is).
#define TOUCH_SPI_BUS FSPI
#else
#define TOUCH_SPI_BUS HSPI
#endif
SPIClass touchscreenSPI(TOUCH_SPI_BUS);

#ifndef XPT2046_IRQ
#define XPT2046_IRQ 255
#endif

XPT2046_Touchscreen ts(XPT2046_CS, XPT2046_IRQ);
bool feature_active = false;

static bool s_touchInitialized = false;

#ifndef TOUCH_ROTATION
#if defined(BOARD_ESP32_DIV_V2)
#define TOUCH_ROTATION 0
#else
#define TOUCH_ROTATION TFT_ROTATION
#endif
#endif

#if defined(BOARD_NM_CYD_C5)
/* Mark 1.19: Bruce touch stack wholesale (README analysis).
 * Driver: CYD28_TouchR(320,240) exactly as Bruce hal/inputs/touch.cpp
 * constructs it; begin(&tft.getSPIinstance()) exactly as Bruce
 * hal_touch_init(xpt_shared_spi=true); threshold = Bruce default 300.
 * Mapping: Bruce hal_touch_read with NM-CYD-C5 touchCfg arrays
 * (interface.cpp) at DIV portrait rotation r=2:
 *   SwapXY[2]=true, MirrorX[2]=false, MirrorY[2]=true,
 *   panelSize portrait w=240 h=320.
 *   p = getPointScaled(): xx=(xraw-x0)*320/(x1-x0),
 *                         yy=(yraw-y0)*240/(y1-y0)
 *   swap -> x=yy, y=xx; mirrorY -> y=320-xx. Clamp to panel.
 * Calibration params live in settings fields (Bruce x0/x1/y0/y1,
 * rot flags 0) and are pushed via setTouch() on every
 * setupTouchscreen() call, like Bruce loadTouchCalibration(). */
static CYD28_TouchR bruceTouch(320, 240);
static bool s_bruceTouchBegun = false;

static void applyTouchCalFromSettings() {
  auto& s = settings();
  uint16_t params[5] = {s.touchXMin, s.touchXMax,
                        s.touchYMin, s.touchYMax, 0};
  bruceTouch.setTouch(params);
}

static bool readSharedTouchSample(int16_t& x, int16_t& y, int16_t& z, uint16_t zThresh) {
  (void)zThresh; // Bruce threshold 300 fixed in driver
  if (!s_touchInitialized) return false;
  /* Mark 1.28: 6ms sample cache. isButtonPressed() is polled for 5 nav
   * slots + exit + edge checks every feature loop, and each poll did a
   * full XPT2046 SPI sample on the shared display bus -> touch polling
   * itself was a lag source. 6ms staleness is below tap perception. */
  static uint32_t s_cacheMs = 0;
  static bool s_cacheOk = false;
  static int16_t s_cx = 0, s_cy = 0, s_cz = 0;
  const uint32_t nowMs = millis();
  if (nowMs - s_cacheMs < 6u) {
    x = s_cx; y = s_cy; z = s_cz;
    return s_cacheOk;
  }
  s_cacheMs = nowMs;
  tft.endWrite();
  if (!bruceTouch.touched()) { x = 0; y = 0; z = 0; s_cx = s_cy = s_cz = 0; s_cacheOk = false; return false; }
  CYD28_TS_Point p = bruceTouch.getPointRaw();
  x = p.x; // xraw = Y-command
  y = p.y; // yraw = X-command
  z = p.z;
  s_cx = x; s_cy = y; s_cz = z; s_cacheOk = true;
  return true;
}
#elif TOUCH_SHARES_TFT_SPI
static void applyTouchRotation(int16_t rawX, int16_t rawY, int16_t& x, int16_t& y) {
  switch (TOUCH_ROTATION) {
    case 0: x = 4095 - rawY; y = rawX; break;
    case 1: x = rawX; y = rawY; break;
    case 2: x = rawY; y = 4095 - rawX; break;
    default: x = 4095 - rawX; y = 4095 - rawY; break;
  }
}
static bool readSharedTouchSample(int16_t& x, int16_t& y, int16_t& z, uint16_t zThresh) {
  if (!s_touchInitialized) return false;
  tft.endWrite();
  z = (int16_t)tft.getTouchRawZ();
  if (z < (int16_t)zThresh) { x = 0; y = 0; return false; }
  uint16_t rawX = 0, rawY = 0;
  tft.getTouchRaw(&rawX, &rawY);
  applyTouchRotation((int16_t)rawX, (int16_t)rawY, x, y);
  return true;
}
#endif

static void ensureTouchSpiReady() {
#if !TOUCH_SHARES_TFT_SPI
  touchscreenSPI.begin(XPT2046_CLK, XPT2046_MISO, XPT2046_MOSI, XPT2046_CS);
#endif
}

static bool touchSampleOk(uint16_t zThresh, int16_t& rawX, int16_t& rawY,
                          int16_t* zOut = nullptr) {
#if TOUCH_SHARES_TFT_SPI
  int16_t z = 0;
  bool ok = readSharedTouchSample(rawX, rawY, z, zThresh);
  if (zOut) *zOut = z;
  return ok;
#else
  ensureTouchSpiReady();
#if defined(XPT2046_IRQ) && (XPT2046_IRQ < 255)
  if (!ts.tirqTouched()) {
    return false;
  }
#endif
  if (!ts.touched()) {
    return false;
  }
  TS_Point p = ts.getPoint();
  if (p.z < (int16_t)zThresh) {
    return false;
  }
  rawX = p.x;
  rawY = p.y;
  return true;
#endif
}

void setupTouchscreen() {
#if defined(BOARD_NM_CYD_C5)
  if (!s_bruceTouchBegun) {
    pinMode(XPT2046_CS, OUTPUT);
    digitalWrite(XPT2046_CS, HIGH);
    tft.endWrite();
    s_bruceTouchBegun = bruceTouch.begin(&tft.getSPIinstance());
    Serial.printf("[touch] Bruce CYD28 begin(shared TFT SPI) = %d\n",
                  (int)s_bruceTouchBegun);
  }
  applyTouchCalFromSettings(); // Bruce loadTouchCalibration equivalent
  s_touchInitialized = true;
  return;
#else
  if (s_touchInitialized) {
    return;
  }
#if TOUCH_SHARES_TFT_SPI
  pinMode(XPT2046_CS, OUTPUT);
  digitalWrite(XPT2046_CS, HIGH);
#else
  ensureTouchSpiReady();
  ts.begin(touchscreenSPI);
  ts.setRotation(TOUCH_ROTATION);
#endif
  s_touchInitialized = true;
#endif
}

extern XPT2046_Touchscreen ts;

static bool s_down = false; // Mark 1.13: file-scope so it can be reset

void touchResetState() { s_down = false; }

bool isTouchDown(uint16_t zThresh) {
#if defined(BOARD_NM_CYD_C5)
  (void)zThresh;
  if (!s_touchInitialized) return false;
  // Mark 1.31: 8ms cache (was a fresh SPI sample per call, several
  // per loop iteration across nav/exit/menu checks).
  static uint32_t s_downMs = 0;
  if (millis() - s_downMs < 8) return s_down;
  s_downMs = millis();
  tft.endWrite();
  s_down = bruceTouch.touched();
  return s_down;
#endif
  // Debounce/hysteresis: press needs full threshold, release uses a lower
  // one so a held finger does not flicker. Touch is the only input on
  // NM-CYD-C5, so this must never feel sticky or drop taps.
  int16_t x = 0;
  int16_t y = 0;
  const uint16_t thresh = s_down ? (uint16_t)(zThresh / 2) : zThresh;
  s_down = touchSampleOk(thresh, x, y);
  return s_down;
}

bool isTouchDownDismiss(uint16_t zThresh) {
  return isTouchDown(zThresh);
}

bool readTouchRawXY(int16_t& x, int16_t& y, uint16_t zThresh, int16_t* zOut) {
  return touchSampleOk(zThresh, x, y, zOut);
}

static void mapTouchToScreen(int16_t rawX, int16_t rawY, int& x, int& y) {
  auto& s = settings();
#if defined(BOARD_NM_CYD_C5)
  // Bruce convertRawXY (flags 0, 320x240) + hal_touch_read r=2
  // (swap, mirrorY, panel 240x320). rawX=xraw=Y-cmd, rawY=yraw=X-cmd.
  int xx = (int)(rawX - (int)s.touchXMin) * 320 /
           ((int)s.touchXMax - (int)s.touchXMin);
  int yy = (int)(rawY - (int)s.touchYMin) * 240 /
           ((int)s.touchYMax - (int)s.touchYMin);
  x = yy;
  y = 320 - xx;
  x = constrain(x, 0, TFT_WIDTH - 1);
  y = constrain(y, 0, TFT_HEIGHT - 1);
#elif defined(BOARD_CYD)
  // Same axis order as the RNT CYD touch test (no inverted Y).
  x = ::map(rawX, s.touchXMin, s.touchXMax, 0, TFT_WIDTH - 1);
  y = ::map(rawY, s.touchYMin, s.touchYMax, 0, TFT_HEIGHT - 1);
  x = constrain(x, 0, TFT_WIDTH - 1);
  y = constrain(y, 0, TFT_HEIGHT - 1);
#else
  x = ::map(rawX, s.touchXMin, s.touchXMax, 0, TFT_WIDTH - 1);
  y = ::map(rawY, s.touchYMax, s.touchYMin, 0, TFT_HEIGHT - 1);
#endif
}

/* Mark 1.21: light EMA smoothing. First sample of a touch passes
 * through unsmoothed (tap accuracy unchanged); later samples blend
 * 40% new to cut jitter. >40px jump snaps (fast slide). Reset on
 * release. Bruce mapping/calibration untouched. */
static bool s_smoothInit = false;
static float s_smoothX = 0, s_smoothY = 0;
static void smoothTouch(int& x, int& y) {
  if (!s_smoothInit) {
    s_smoothX = x; s_smoothY = y; s_smoothInit = true; return;
  }
  float dx = x - s_smoothX, dy = y - s_smoothY;
  if (dx * dx + dy * dy > 40.0f * 40.0f) {
    s_smoothX = x; s_smoothY = y; return;
  }
  s_smoothX += dx * 0.4f;
  s_smoothY += dy * 0.4f;
  x = (int)(s_smoothX + 0.5f);
  y = (int)(s_smoothY + 0.5f);
}

bool readTouchXY(int& x, int& y) {
  int16_t rawX = 0;
  int16_t rawY = 0;
  if (!touchSampleOk(200, rawX, rawY)) {
    s_smoothInit = false;
    return false;
  }
  mapTouchToScreen(rawX, rawY, x, y);
  smoothTouch(x, y);
  // Mark 1.31: touch Serial.printf hot path removed
  return true;
}

bool readTouchXYDismiss(int& x, int& y) {
  int16_t rawX = 0;
  int16_t rawY = 0;
  if (!touchSampleOk(120, rawX, rawY)) {
    s_smoothInit = false;
    return false;
  }
  mapTouchToScreen(rawX, rawY, x, y);
  smoothTouch(x, y);
  return true;
}
