#pragma once

#include <stdint.h>

/** PN532-based RFID/NFC (ported from NullTag-style flows). Install "Adafruit PN532". */
namespace RfidNfc {

/** Probe PN532 on I2C (NM-CYD-C5: SDA9/SCL8; other boards software SPI). Re-probes on every call. */ // Mark 1.22
bool begin();

/** True after successful begin(). */
bool hardwareOk();
bool probeCancelled(); // Mark 1.31 user cancelled the probe

/** Clear cached clone source (optional). */
void resetCloneBuffer();

/** Clear session-retry flag before entering a feature loop. */
void clearSessionRetry();

/** @return true once if user pressed Ready on a failure result screen. */
bool consumeSessionRetry();

void sessionCardReader();
void sessionClone();
void sessionErase();
void sessionDump();
void sessionDecodeAccess();
void sessionJamReader();
void sessionDisruptEmulate();
void sessionTagDisrupt();

} // namespace RfidNfc
