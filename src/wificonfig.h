#ifndef WIFICONFIG_H
#define WIFICONFIG_H

#include <DNSServer.h>
#include <EEPROM.h>
#include <ESPmDNS.h>
#include <PCF8574.h>
#include <Preferences.h>
#include <SD.h>
#include <FS.h>
#include <WebServer.h>
#include <TFT_eSPI.h>
#include <Update.h>
#include <WiFi.h>
#include <Wire.h>
#include <XPT2046_Touchscreen.h>
#include <cstddef>
#include <esp_wifi.h>
#include <nvs_flash.h>
#include <stdio.h>
#include <string>
#include "WiFi.h"
#include "arduinoFFT.h"
#include "esp_event.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_wifi_types.h"
#include "nvs_flash.h"
#include "shared.h"
#include "utils.h"

extern TFT_eSPI tft;
extern PCF8574 pcf;

/* Mark1: std removed */

namespace PacketMonitor {
  void ptmSetup();
  void ptmLoop();
  void exit(); // Mark 1.31 idempotent, dispatcher-called
}

namespace BeaconSpammer {
  void beaconSpamSetup();
  void beaconSpamLoop();
  void exit(); // Mark 1.31 idempotent, dispatcher-called
}

namespace DeauthDetect {
  void deauthdetectSetup();
  void deauthdetectLoop();
  void exit(); // Mark 1.31 idempotent, dispatcher-called
}

namespace WifiScan {
  void wifiscanSetup();
  void wifiscanLoop();
  void exit(); // Mark 1.31
  // Mark 1.34: shared header WiFi count -- last known network count
  // from ANY completed scan (background or manual), published in
  // wifi.cpp via wifiPublishScanCount(). No count var in shared.h.
  int  getLastCount();
  // Mark 1.34: Auto Scan background scanner (cooperative, loop task).
  void startBackgroundScanner();
  void backgroundTick();
  void stopBackgroundScan();
}

namespace CaptivePortal {
  void cportalSetup();
  void cportalLoop();
  void exit(); // Mark 1.31 idempotent, dispatcher-called
}

namespace Deauther {
  void deautherSetup();
  void deautherLoop();
  void exit(); // Mark 1.31 idempotent, dispatcher-called
}
namespace ProbeRequestFlood {
  void probeRequestFloodSetup();
  void probeRequestFloodLoop();
  void exit(); // Mark 1.31 idempotent, dispatcher-called
}

namespace HiddenSsidReveal {
  void hiddenSsidSetup();
  void hiddenSsidLoop();
  void exit(); // Mark 1.31 idempotent, dispatcher-called
}

namespace WpsScanner {
  void wpsScannerSetup();
  void wpsScannerLoop();
  void exit(); // Mark 1.31 idempotent, dispatcher-called
}

namespace ArpScanner {
  void arpScannerSetup();
  void arpScannerLoop();
  void exit(); // Mark 1.31 idempotent, dispatcher-called
}

namespace KarmaAttack {
  void karmaSetup();
  void karmaLoop();
  void exit(); // Mark 1.31 idempotent, dispatcher-called
}

namespace FirmwareUpdate {
  void updateSetup();
  void updateLoop();
}

#endif
