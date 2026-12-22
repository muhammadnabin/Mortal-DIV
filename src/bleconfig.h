#ifndef BLECONFIG_H
#define BLECONFIG_H

#include <Arduino.h>
#include <PCF8574.h>
#include <RF24.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <Wire.h>
#include <XPT2046_Touchscreen.h>
#include <nRF24L01.h>
#include "BleCompat.h"
#include "esp_bt.h"
#if !defined(BOARD_NM_CYD_C5)
#include "esp_bt_main.h"
#include "esp_gap_bt_api.h"
#endif
#include "esp_wifi.h"
#include "shared.h"
#include "utils.h"

extern TFT_eSPI tft;
extern PCF8574 pcf;

/* Mark 1.34: BLE stack is init-once, NEVER deinited (1.33
 * deinit-on-exit caused BLE-scan exit panic + dead re-entry scans
 * on the C5). ensureBleStackReady() frees background radio work
 * and retries before refusing on low heap;
 * ensureBleStackReadyFeature() also turns WiFi off first (even if
 * the stack is already up). bleStackTeardown() stops adv/scan,
 * drops peers and clears server/scan callbacks, then leaves the
 * stack up idle. Background scan never inits the stack. Note:
 * this header is not included by the current build (merged into
 * config.h); declarations kept in sync here. */
bool ensureBleStackReady();
/* REAUDIT 14: BLE feature entry variant -- WiFi off before init
 * (wardriver alternating scans use ensureBleStackReady()). */
bool ensureBleStackReadyFeature();
/* REAUDIT 11: bumped per (re)init; once-registered GATT services
 * (Ducky HID) re-register + re-apply security when it changes. */
uint32_t bleStackGeneration();
void bleStackTeardown();

namespace BleJammer {
void blejamSetup();
void blejamLoop();
void exit();
}

namespace BleSpoofer {
  void spooferSetup();
  void spooferLoop();
  void exit();
}

namespace SourApple {
  void sourappleSetup();
  void sourappleLoop();
  void exit();
}

namespace AirTagSpoofer {
  void airTagSetup();
  void airTagLoop();
  void exit();
}

namespace AirTagSniffer {
  void airTagSnifferSetup();
  void airTagSnifferLoop();
  void exit();
}

namespace BleSkimmer {
  void bleSkimmerSetup();
  void bleSkimmerLoop();
  void exit();
}

namespace BleScan {
  void bleScanSetup();
  void bleScanLoop();
  void exit();

  void startBackgroundScanner();
  void backgroundTick();
  void stopBackgroundScan(); // Mark 1.28
  int  getLastCount();
}

namespace Scanner {
  void scannerSetup();
  void scannerLoop();
  void exit();
}

namespace ProtoKill {
  void prokillLoop();
  void prokillSetup();
  void exit();
}

namespace EsbSniffer {
  void esbSnifferSetup();
  void esbSnifferLoop();
  void exit();
}

namespace EsbReplay {
  void esbReplaySetup();
  void esbReplayLoop();
  void exit();
}

namespace MouseJack {
  void mouseJackSetup();
  void mouseJackLoop();
  void exit();
}

namespace MouseJackInject {
  void mouseJackInjectSetup();
  void mouseJackInjectLoop();
  void exit();
}

namespace BleSniffer {
  void blesnifferLoop();
  void blesnifferSetup();
  void stopOnly(); // REAUDIT 44: stop scan, keep stack up
  void exit();
}

#endif
