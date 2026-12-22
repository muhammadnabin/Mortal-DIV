#pragma once
#include <Arduino.h>

/* Mark 1.27 sound engine (NM-CYD-C5 SC8002B amp on IO26).
 * One dedicated task owns the speaker LEDC channel; callers only
 * enqueue an effect and return immediately. The task always silences
 * the pin after every note, even while a feature loop blocks the UI
 * task. Every place has its OWN effect (pitch + rhythm + duty), not
 * one beep everywhere (Nabin, Mark 1.26 test). */
enum class SoundFx : uint8_t {
  Boot,       // hacking-style skull intro (chirps + resolve)
  Select,     // entering an option (rising two-note)
  Back,       // leaving / back (falling two-note)
  Move,       // menu navigation tick (low, very short)
  Key,        // keyboard key (higher, tiny)
  ScanStart,  // scan begins (upward sweep)
  ScanDone,   // scan finished, results found (down sweep + resolve)
  Radar,      // scanner ping with echo (nRF24/SubGHz sweep)
  Detect,     // signal detected (double high chirp)
  Card,       // RFID/NFC tag (triple mid blip)
  Capture,    // capture/record done (two-click)
  Jam,        // jammer on (low pulsing)
  IrSend,     // IR transmit (descending zap)
  GpsFix,     // GPS fix acquired (pleasant three-note)
  Success,    // done OK (rising arpeggio)
  Error,      // notice / failure (low double)
  Send,       // TX / replay send
  ToggleOn,
  ToggleOff,
};

/* Create queue+task once, attach LEDC once. Call early in setup(),
 * before the boot animation. Safe to call again (no-op). */
void soundInit();
bool powerCapsActive(); // Mark 1.33 defined in Mortal-DIV.ino (duty cap)

/* Enqueue an effect; never blocks. Dropped if speaker disabled in
 * Settings, if init has not run, or if the queue is already busy. */
void soundPlay(SoundFx fx);

/* Silence now and drop queued notes (speaker toggled off). */
void soundStop();
