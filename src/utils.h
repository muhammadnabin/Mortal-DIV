#ifndef UTILS_H
#define UTILS_H

#include <SD.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <WiFi.h>
#include <XPT2046_Touchscreen.h>
#include "SettingsStore.h"
#include "Touchscreen.h"
#include "shared.h"
#include "sound.h"  // Mark 1.27 effects available in every feature

#ifdef TFT_GREEN
#undef TFT_GREEN
#endif
#define TFT_GREEN GREEN

extern TFT_eSPI tft;

// Obfuscated-string helpers (XOR decode, then print).
void tftPrintObf(const uint8_t* data, size_t len, uint8_t key = k0());
void tftPrintlnObf(const uint8_t* data, size_t len, uint8_t key = k0());
void serialPrintObf(const uint8_t* data, size_t len, bool newline = false, uint8_t key = k0());

void updateStatusBar();
/** Stop GPS wardriver background task before WiFi/BLE features use the radio. */
void pauseBackgroundRadioTasks();
/* Sequential Auto Scan scheduler: WiFi -> BLE -> 15 s pause. */
bool autoScanWifiTurn();
bool autoScanBleTurn();
void autoScanWifiFinished();
void autoScanBleFinished();
void autoScanRequestImmediate();
bool autoScanAnyRunning();
float readBatteryVoltage();
float readInternalTemperature();
bool isSDCardAvailable(bool allowRemount = true); // Mark 1.33 draw paths pass false (cache only)
/** Mark 1.33 boot power caps: true until menu/feature stable window passes. */
bool powerCapsActive();
void powerStableTick();
/** TX cap (0.25 dBm units) while boot caps active, 0 = no cap. */
int8_t powerCapTxPower();
/** Restore pre-cap WiFi TX power (wifi.cpp); final stagger stage. */
void wifiTxPowerRestore();
/** Redraw sticky radio-error box until it expires (wifi.cpp). */
void wifiRadioErrorTick();
/** After SPI is used for another device (nRF24 / CC1101 / PN532), restore pins,
 *  deselect other chip-selects, and remount SD. No GPIO pin remapping. */
void restoreSdAfterSharedSpi();
/** Reclaim shared SPI pins for CC1101/nRF without mounting SD (SD.begin raises
 *  the SPI clock and can leave the bus unusable for SubGHz until reboot). */
void reclaimSharedSpiBus();
/** Hold SD CS high and set a CC1101-safe SPI rate on the shared bus. */
void holdSdInactiveOnSharedSpi();
void drawStatusBar(float batteryVoltage, bool forceUpdate = false, bool bottomSeparator = false);
void startStatusBarTask();
/** Mark 1.27: SD insert-after-boot retry + bg radio ticks run ONLY from
 *  the Arduino loop task (16 KB stack, same task as TFT drawing).
 *  Mark 1.25 ran SD.begin() from the 2 KB status-bar task on the shared
 *  SPI bus -> stack overflow / SPI race -> repeated auto-restart. */
void sdBackgroundTick();
bool sdFsMounted();
/** Request a status bar pass on the next update (e.g. after SD or ward state changes). */
void requestStatusBarRedraw();

/** Init NimBLE once (releases unused Classic BT RAM first). Safe to call repeatedly. */
bool ensureBleStackReady();

/** Allow another SD mount attempt (clears v1 boot "gave up" latch). */
void sdRetryMount();

extern bool feature_exit_requested;

extern void setBrightness(uint8_t value);
extern void neoPixelApply(bool enabled, uint8_t level); // Mark 1.21
bool isButtonPressed(int buttonPin);
/** Mark 1.22: bounded wait (<=1500 ms, 5 ms poll) for the finger to lift
 *  after a tap, so the press cannot leak into the next screen/feature.
 *  Also clears touch-nav edge state. No-op when not touching. */
void waitTouchLift();
/** Mark 1.22: draw one centered skull loading frame (0..9), no delay. */
void loadingFrame(int frame, uint16_t color);
/** True while the PCF8574 button for this pin is held (no touch nav). */
bool isPhysicalButtonPressed(int buttonPin);
/** True while a touch nav slot for this pin is held (ignores physical buttons). */
bool isTouchNavButtonPressed(int buttonPin);
/** True once per touch nav press (ignores physical buttons). */
bool isTouchNavButtonPressedEdge(int buttonPin);
/** True once per press (touch nav edge or PCF falling edge). */
bool isButtonPressedEdge(int buttonPin);
/** Exit/back: level-sensitive so slow feature loops still catch PCF + touch nav. */
bool featureExitButtonPressed();
void setTouchButtonInputEnabled(bool enabled);
void drawTouchButtonCue();
void invalidateTouchButtonCue();
void redrawTouchButtonBar();
/** Clear touch-nav edge state after a full-screen overlay (keyboard, etc.). */
void resetTouchNavHeldState();
/** Draw the touch nav bar once (no-op if already drawn). */
void maintainTouchNavBar();
/** Pixels reserved at the bottom for the touch nav bar (0 when hidden). */
int16_t touchNavReservedHeight();
/** Lowest Y coordinate features should draw into (exclusive of nav bar). */
int16_t touchNavContentBottomY();
/** Clear feature body only; leaves the touch nav bar intact. */
void featureClearContent(uint16_t color = BLACK);
/** True when the on-screen touch nav bar is active for the current feature. */
bool featureHasTouchNavBar();
/** Override nav slots with text labels (nullptr = default icon for that slot). */
void setTouchNavLabels(const char* left, const char* down, const char* center,
                       const char* up, const char* right);
bool initPcf8574Buttons();
uint8_t getPcf8574Address();
void sdSpiInit();
bool sdMountChipSelect(uint8_t cs);

extern float currentBatteryVoltage;

void initDisplay();
void showNotification(const char* title, const char* message);
void hideNotification();

enum class NotificationAction : uint8_t { None, Close, Ok, Save };
void showNotificationActions(const char* title, const char* message, bool showSave);
bool isNotificationVisible();
/** Repaint the modal after a full-screen or body redraw covered it (same cached title/message). */
void notificationRedrawIfVisible();
NotificationAction notificationHandleTouch(int x, int y);
void printWrappedText(int x, int y, int maxWidth, const char* text);
void loading(int frameDelay, uint16_t color, int16_t x, int16_t y, int repeats, bool center, bool scanSound = true);
void displayLogo(uint16_t color, int displayTime);
void initSDCard();
/** Mark 1.20 (NM-CYD-C5): probe HAT RF module on shared SPI (CS9).
 *  cc1101=false -> nRF24, true -> CC1101. If absent (HAT switch in the
 *  wrong position / module missing) shows a clear on-screen warning
 *  (tap or ~2.5 s to continue) and returns false. Other boards: true. */
bool rfModuleCheckOrWarn(bool cc1101);

namespace AppSettingsUI{ void setup(); void loop(); }
namespace TouchCalib{ void setup(); void loop(); }
namespace TouchTest{ void setup(); void loop(); }

namespace Terminal {
  void terminalSetup();
  void terminalLoop();
  void terminalExit(); // Mark 1.30 scroll/baud reset on any exit path
}

namespace SystemMonitor { void setup(); void loop(); }
namespace SdFileManager {
  void setup();
  void loop();
}

namespace MortalUI {
  constexpr uint16_t CYAN = 0x07FF, YELLOW = 0xFFE0, GRID = 0x0140, PANEL = 0x0102;
  void gridBg(int y0=0,int y1=-1);
  void panel(int x,int y,int w,int h,bool selected=false,uint16_t edge=0);
  void header(const char* title,const char* sub=nullptr);
  void chip(int x,int y,const char* text,uint16_t color);
  void glitchText(int x,int y,const char* text,uint8_t font=2);
}
namespace FeatureUI {
  enum class ButtonStyle : uint8_t { Primary, Secondary, Danger };

  struct Button {
    int16_t x, y, w, h;
    const char* label;
    ButtonStyle style;
    bool disabled;
  };

  constexpr int16_t FOOTER_H = 34;
  constexpr int16_t BTN_H    = 26;
  constexpr int16_t PAD_X    = 8;
  constexpr int16_t GAP_X    = 8;

  void drawFooterBg();

  void drawButtonRect(int x, int y, int w, int h,
                      const char* label,
                      ButtonStyle style,
                      bool pressed = false,
                      bool disabled = false,
                      uint8_t font = 2);

  inline void drawButton(const Button& b, bool pressed = false) {
    drawButtonRect(b.x, b.y, b.w, b.h, b.label, b.style, pressed, b.disabled);
  }

  void layoutFooter3(Button (&btns)[3],
                     const char* l0, ButtonStyle s0,
                     const char* l1, ButtonStyle s1,
                     const char* l2, ButtonStyle s2,
                     bool d0=false, bool d1=false, bool d2=false);
  void layoutFooter2(Button (&btns)[2],
                     const char* l0, ButtonStyle s0,
                     const char* l1, ButtonStyle s1,
                     bool d0=false, bool d1=false);
  void layoutFooter4(Button (&btns)[4],
                     const char* l0, ButtonStyle s0,
                     const char* l1, ButtonStyle s1,
                     const char* l2, ButtonStyle s2,
                     const char* l3, ButtonStyle s3,
                     bool d0=false, bool d1=false, bool d2=false, bool d3=false);
  void layoutFooter1(Button& btn, const char* label, ButtonStyle style, bool disabled=false);
  void layoutFooter5(Button (&btns)[5],
                     const char* l0, ButtonStyle s0,
                     const char* l1, ButtonStyle s1,
                     const char* l2, ButtonStyle s2,
                     const char* l3, ButtonStyle s3,
                     const char* l4, ButtonStyle s4,
                     bool d0=false, bool d1=false, bool d2=false, bool d3=false, bool d4=false);

  int hit(const Button* btns, int n, int x, int y);
}

#endif
 