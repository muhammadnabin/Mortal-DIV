#pragma once

namespace IRRemoteFeature {
  void setup();
  void loop();
  void exit(); // Mark 1.22: idempotent RX disarm + pin restore
}

namespace IRSavedProfile {
  void setup();
  void loop();
  void exit(); // Mark 1.22: restore TX/CS pins
}

namespace IRUniversalController {
  void setup();
  void loop();
  void exit(); // Mark 1.22: restore TX/CS pins
}

// Mark 1.34: standalone IR-menu feature "Mortal TV-B-Gone", listed
// below Universal Controller (menu wiring in Mortal-DIV.ino). Not
// inside Universal Remote anymore.
namespace IRMortalTvBgone {
  void setup();
  void loop();
  void exit(); // idempotent: LED off + restore TX/CS pins
}
