#ifndef SUBCONFIG_H
#define SUBCONFIG_H

#include <EEPROM.h>
#include <ELECHOUSE_CC1101_SRC_DRV.h>
#include <PCF8574.h>
#include <RCSwitch.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <Wire.h>
#include <cstddef>
#include <stdio.h>
#include <string>
#include "arduinoFFT.h"
#include "shared.h"
#include "utils.h"

extern TFT_eSPI tft;
extern PCF8574 pcf;

namespace replayat {
  void ReplayAttackSetup();
  void ReplayAttackLoop();
  void ReplayAttackExit(); // Mark 1.22 cleanup
}

namespace SavedProfile {
  void saveSetup();
  void saveLoop();
  void saveExit(); // Mark 1.22 cleanup
}

namespace subjammer {
  void subjammerSetup();
  void subjammerLoop();
  void subjammerExit(); // Mark 1.22 cleanup
}

namespace SubBrute {
  void subBruteSetup();
  void subBruteLoop();
}

namespace jammingdetector {
  void Setup();
  void Loop();
}

#endif
