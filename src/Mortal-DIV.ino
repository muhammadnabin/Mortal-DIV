#include <Arduino.h>
#include <FS.h>
#include <WebServer.h> // before TFT_eSPI: FS_NO_GLOBALS would hide fs::FS
#include <PCF8574.h>
#include <TFT_eSPI.h>
#include <Wire.h>
#include "SettingsStore.h"
#include "Touchscreen.h"
#include "config.h"
#include "ducky.h"
#include "icon.h"
#include "ir.h"
#include "gps.h"
#include "rfid.h"
#include "shared.h"
#include "sound.h"
#include "utils.h"
#include "esp_ota_ops.h" // Mark 1.30 OTA rollback marking
#include "esp_app_desc.h"
#include "esp_idf_version.h"

/* App descriptor: the prebuilt Arduino libs stamp version/project
 * as the lib-builder's own ("idf-master-..."/"arduino-lib-builder").
 * Defining esp_app_desc here (sketch object links before the libs,
 * --allow-multiple-definition is already in build_flags) puts the
 * real Mortal DIV version in the image descriptor at 0x20, which
 * OTA/SD validation and esp_app_get_description() read. Fields
 * mirror the lib default (mmu_page_size 16, max efuse rev 99);
 * esptool patches app_elf_sha256 at image offset 0xB0. */
extern "C" const esp_app_desc_t esp_app_desc
    __attribute__((section(".rodata_desc"), used)) = {
        ESP_APP_DESC_MAGIC_WORD, 0, {0, 0},
        MORTALDIV_VERSION, "Mortal DIV", __TIME__, __DATE__, IDF_VER,
        {0}, 0, 99, 16, {0, 0, 0}, {0}};

#if defined(BOARD_CYD) || defined(BOARD_LEGACY_V1)
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#endif

/* Mark 1.9: lazify REVERTED. Hardware Mark 1.8: NeoPixel GREEN steady,
 * white screen — setup() reached but CYAN (after constructDivGlobals)
 * never did, even though TFT_eSPI/PCF8574 ctors are trivial (field
 * stores + psramFound()). The placement-new/reference-binding scheme
 * itself is the prime suspect. Back to plain globals exactly like
 * upstream DIV and the working MINIMAL build (static TFT_eSPI tft;).
 * Static init demonstrably survives now (1.7/1.8 reached setup with
 * RF24x3/PN532/RCSwitch/FFT/HardwareSerial/WebServer/DNSServer/
 * Preferences globals all constructed), so no global needs lazifying. */
TFT_eSPI tft = TFT_eSPI(); // upstream BOARD_CYD form
PCF8574 pcf(PCF8574_I2C_ADDR);

/* Mark 1.3: match Bruce nm-cyd-c5 (src/main.cpp) — 16 KB loop task stack
 * instead of the 8 KB Arduino default. */
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

/* Mark 1.5 crash-loop hunt. Mark 1.4 hardware: beep+backlight-blink repeat
 * forever, NeoPixel steady WHITE, white screen, no splash = reboot loop
 * after ctor(101), crash before red splash. NeoPixel white = WS2812 high
 * pulses too long (digitalWrite overhead pushed T0H over threshold, every
 * bit read as 1).
 * Mark 1.5: RTC_NOINIT stage capture. Each boot stage writes its number;
 * next boot's ctor(101) beeps out the PREVIOUS boot's last stage as
 * 1 long beep + N short beeps, so the crash point is audible even in a
 * loop. Stages: 1 ctor101 entry, 2 ctor101 exit, 3 DIV .ino globals done
 * (ctor 65535, mid init_array), 4 setup entry, 5 after Serial.begin,
 * 6 before tft.init, 7 after tft.init, 8 after red splash, 9 menu ready.
 * Backlight blink removed (brownout load suspect: speaker+backlight
 * toggling at boot); markers kept short and non-hanging (no LEDC/delay). */
/* Mark 1.6: stage-2 crash fix attempt. Mark 1.5 hardware: NeoPixel GREEN
 * steady (red intended -> this LED is RGB order, not GRB; fixed below),
 * beep loop 1 long + 2 short = previous stage 2, crash in static ctors
 * after ctor(101) and before stage 3. Changes: tft/pcf/touchscreenSPI/ts
 * lazified (placement-new in setup), NeoPixel RGB order + dimmer,
 * shorter/quieter marker beeps (brownout load), and reset-reason prefix
 * beeps so crash vs brownout vs watchdog is audible: before the stage
 * pattern, N long beeps + pause = 1 brownout, 2 watchdog, 3 panic/SW
 * reset, 4 CPU lockup, 0 other/power-on. Then 1 long + stage short. */
#if defined(BOARD_NM_CYD_C5)
#include "esp_cpu.h"
#include "esp_rom_sys.h"
#include "esp_system.h"
#include "soc/gpio_reg.h"
#include "soc/reset_reasons.h"
#include "soc/soc.h"
static RTC_NOINIT_ATTR uint32_t s_bootMagic;
static RTC_NOINIT_ATTR uint32_t s_bootStage;
static RTC_NOINIT_ATTR uint32_t s_bootCount;
static RTC_NOINIT_ATTR uint32_t s_resetReasonRom;
#define BOOT_MAGIC 0xD15C0DE5u
static void bootMark(uint32_t stage) { s_bootMagic = BOOT_MAGIC; s_bootStage = stage; }
/* WS2812 (IO27) bitbang via direct GPIO registers (digitalWrite overhead
 * broke Mark 1.4 timing -> white). 240 MHz: T0H 0.35us=84cyc, T1H
 * 0.70us=168cyc, period 1.25us=300cyc. Byte order is GRB (standard
 * WS2812): Mark 1.5/1.6 sent {r,g,b}, so red-intended (12,0,0) landed
 * in the GREEN channel and showed green both times. Fixed Mark 1.7. */
static bool s_lowPowerBoot = false; // Mark 1.32 brownout loop-breaker
/* Mark 1.33: conservative caps on EVERY boot (first weak-battery boot
 * included, not only after a brownout already happened). Caps lift
 * only once the menu/feature has run stably (powerStableTick):
 * 2 s normal boot, 8 s after a brownout/pwr-glitch boot. Until then
 * backlight/NeoPixel/sound/TX are capped no matter who asks
 * (Settings included: the caps live in the setters below). */
static bool s_powerCapsActive = true;
static uint32_t s_menuStableSinceMs = 0;
bool powerCapsActive() { return s_powerCapsActive; }
/* Background-radio suppression follows the caps, so a brownout boot
 * is not stuck low-power for the whole session once stable. */
bool lowPowerBoot() { return s_lowPowerBoot && s_powerCapsActive; }
static uint8_t powerCapBrightness(uint8_t v) {
  if (!s_powerCapsActive) return v;
  const uint8_t cap = s_lowPowerBoot ? 80 : 128;
  return v > cap ? cap : v;
}
static uint8_t powerCapNeoPixel(uint8_t level) {
  if (!s_powerCapsActive) return level;
  const uint8_t cap = s_lowPowerBoot ? 16 : 32;
  return level > cap ? cap : level;
}
/* Reaudit 2: WiFi TX was the one uncapped load during boot caps.
 * 0.25 dBm units: 44 = 11 dBm (normal cap), 32 = 8 dBm (brownout
 * boot); 0 = caps lifted, no cap. Applied in wifi.cpp checked
 * helpers, restored as the LAST stagger stage in powerStableTick. */
int8_t powerCapTxPower() {
  if (!s_powerCapsActive) return 0;
  return s_lowPowerBoot ? 32 : 44;
}
static uint8_t s_currentBrightness = 0; // last applied (post-cap) value
void bootMarkStage(uint32_t stage) { bootMark(stage); }
static void ws2812Send(uint8_t r, uint8_t g, uint8_t b) {
  // Mark 1.32: frequency-aware (boot runs 160MHz, menu 240MHz)
  const uint32_t mhz = getCpuFrequencyMhz();
  const uint32_t t0h = mhz * 35 / 100, t1h = mhz * 70 / 100, per = mhz * 125 / 100;
  const uint8_t bytes[3] = {g, r, b};
  pinMode(27, OUTPUT);
  REG_WRITE(GPIO_OUT_W1TC_REG, (1u << 27));
  for (volatile int d = 0; d < 20000; d++) {} // reset latch >50us
  for (int i = 0; i < 3; i++) {
    for (int bit = 7; bit >= 0; bit--) {
      bool one = (bytes[i] >> bit) & 1;
      uint32_t start = esp_cpu_get_cycle_count();
      REG_WRITE(GPIO_OUT_W1TS_REG, (1u << 27));
      while ((uint32_t)(esp_cpu_get_cycle_count() - start) < (one ? t1h : t0h)) {}
      REG_WRITE(GPIO_OUT_W1TC_REG, (1u << 27));
      while ((uint32_t)(esp_cpu_get_cycle_count() - start) < per) {}
    }
  }
}
/* Mark 1.7: NO beeps in constructors. Mark 1.6 ctor beeps were ~83ms
 * "long" / ~17ms short with ~3ms gaps (6000-iteration busy loops), so
 * Nabin heard 3-4 indistinguishable short beeps = reset-reason prefix
 * (0-1) + 1 long + 2 stage shorts, encoding unreadable, plus ~190-440ms
 * of speaker+backlight load during static init (brownout suspect).
 * Clear beeps now run ONLY in setup(): long 600ms, short 150ms,
 * gaps 300-500ms, 2kHz square wave via delayMicroseconds. */
/* Mark 1.8: speaker/sound SKIPPED entirely (Nabin, 2026-12-13 07:21).
 * No beep markers, no speaker/LEDC init anywhere in the boot path;
 * status is NeoPixel colour per setup step only. Code kept present
 * but compiled out; flip to 1 to re-enable later. */
#ifndef DIV_SPEAKER_ENABLED
#define DIV_SPEAKER_ENABLED 1 // Mark 1.25: speaker beep ON (Settings toggle), attach-once post-boot only
#endif
#if DIV_SPEAKER_ENABLED
static void clearBeep(int count, int ms) {
  pinMode(BUZZER_PIN, OUTPUT);
  for (int b = 0; b < count; b++) {
    uint32_t end = millis() + (uint32_t)ms;
    while ((int32_t)(millis() - end) < 0) {
      digitalWrite(BUZZER_PIN, HIGH);
      delayMicroseconds(250);
      digitalWrite(BUZZER_PIN, LOW);
      delayMicroseconds(250);
    }
    digitalWrite(BUZZER_PIN, LOW);
    delay(300); // countable gap between beeps
  }
}
#endif // DIV_SPEAKER_ENABLED (clearBeep)
static uint32_t s_reportPrevStage = 0; // previous boot's last stage, for serial report
#if DIV_SPEAKER_ENABLED
/* Reset-reason prefix: long-beep count before the stage pattern.
 * 1 brownout, 2 watchdog, 3 panic/SW reset, 4 CPU lockup, 0 other. */
static int resetReasonPrefixBeeps(uint32_t romReason) {
  switch (romReason) {
    case RESET_REASON_CHIP_BROWN_OUT: // 0x01 (also power-on value)
    case RESET_REASON_SYS_BROWN_OUT:  // 0x0F
    case RESET_REASON_CORE_PWR_GLITCH:
      return 1;
    case RESET_REASON_CORE_MWDT0:
    case RESET_REASON_CORE_MWDT1:
    case RESET_REASON_CORE_RTC_WDT:
    case RESET_REASON_CPU0_MWDT0:
    case RESET_REASON_CPU0_RTC_WDT:
    case RESET_REASON_SYS_RTC_WDT:
    case RESET_REASON_CPU0_MWDT1:
    case RESET_REASON_SYS_SUPER_WDT:
      return 2;
    case RESET_REASON_CORE_SW:
    case RESET_REASON_CPU0_SW:
      return 3;
    case RESET_REASON_CPU0_LOCKUP:
      return 4;
    default:
      return 0;
  }
}
#endif // DIV_SPEAKER_ENABLED (resetReasonPrefixBeeps)
__attribute__((constructor(101))) static void earlyBootMarker() {
  // Mark 1.7: minimal ctor — backlight + NeoPixel red only, NO beeps,
  // no long blocking (WS2812 send ~0.4ms, interrupts never disabled).
  s_reportPrevStage = (s_bootMagic == BOOT_MAGIC) ? s_bootStage : 0;
  if (s_bootMagic == BOOT_MAGIC) s_bootCount++; else s_bootCount = 1;
  s_resetReasonRom = (uint32_t)esp_rom_get_reset_reason(0);
  bootMark(1);
  /* Mark 1.16: speaker power-on pop (Nabin heard it at switch-on).
   * Amp input IO26 floats while sound is skipped; hold it LOW from
   * the earliest ctor so the amp sees a defined silent input. */
  pinMode(26, OUTPUT);
  digitalWrite(26, LOW);
  pinMode(BACKLIGHT_PIN, OUTPUT);
  digitalWrite(BACKLIGHT_PIN, LOW); // Mark 1.24: dark until first frame (no white glitch)
  // Mark 1.32: deselect HAT modules before TFT clocks the shared SPI
  // bus (floating CS = random selection, MISO contention, extra load).
  pinMode(9, INPUT_PULLUP);              // CC1101 CS/PN532 SS/CSN, I2C-safe
  pinMode(10, OUTPUT); digitalWrite(10, HIGH); // SD CS
  pinMode(8, INPUT_PULLDOWN);            // nRF24 CE low / IR idle
  ws2812Send(0, 0, 0); // Mark 1.30: NeoPixel OFF at boot (diagnostic colours removed; off means off)
  bootMark(2);
}
__attribute__((constructor(65535))) static void lateStaticMarker() {
  bootMark(3); // Mark 1.30: no NeoPixel boot colours
}
/* Mark 1.8: NeoPixel colour per setup step is the ONLY boot status
 * (speaker skipped). Last colour seen = last step completed. */
static void bootLed(uint8_t, uint8_t, uint8_t) {} // Mark 1.30: boot LED ladder removed (NeoPixel obeyed Settings only)
#else
/* Mark 1.33: non-C5 boards have no boot caps; stubs keep setters shared. */
static bool s_lowPowerBoot = false;
static bool s_powerCapsActive = false;
static uint32_t s_menuStableSinceMs = 0;
bool powerCapsActive() { return false; }
bool lowPowerBoot() { return false; }
int8_t powerCapTxPower() { return 0; }
static uint8_t s_currentBrightness = 0;
static uint8_t powerCapBrightness(uint8_t v) { return v; }
static uint8_t powerCapNeoPixel(uint8_t level) { return level; }
#endif

void setBrightness(uint8_t value) {
#if defined(BOARD_NM_CYD_C5)
  /* Mark 1.21: real PWM brightness. Menu has booted reliably since
   * Mark 1.10 and LEDC is already used post-boot (buzzer), so the
   * Mark 1.3 LEDC hang suspicion is stale. Attach once, after
   * tft.init() (first call is post-init), then ledcWrite. Floor
   * keeps the panel from going black at slider 0. */
  static bool s_blAttached = false;
  if (!s_blAttached) {
    ledcAttach(BACKLIGHT_PIN, 5000, 8);
    s_blAttached = true;
  }
  value = powerCapBrightness(value); // Mark 1.33 caps until stable
  if (value < 10) value = 10;
  s_currentBrightness = value; // reaudit 3: ramp starts from actual
  ledcWrite(BACKLIGHT_PIN, value);
#else
  value = powerCapBrightness(value);
  s_currentBrightness = value;
  ledcWrite(BACKLIGHT_PIN, value);
#endif
}

/* Mark 1.21: drive the onboard WS2812 (IO27) from Settings.
 * Previously the NeoPixel toggle was a dead flag: nothing ever
 * called ws2812Send outside boot-stage colours. */
void neoPixelApply(bool enabled, uint8_t level) {
#if defined(BOARD_NM_CYD_C5)
  level = powerCapNeoPixel(level); // Mark 1.33 caps until stable
  if (level > 64) level = 64;
  // Mark 1.30 (Nabin): solid Matrix green only, no per-mode blink and
  // no background work; Settings on/off + brightness are the control.
  // Send twice inside a critical section with an explicit latch: a
  // single interrupt-stretched 0-bit used to latch as 1 and leave the
  // LED on in a random colour even when set off.
  static portMUX_TYPE s_neoMux = portMUX_INITIALIZER_UNLOCKED;
  const uint8_t g = (enabled && level > 0) ? level : 0;
  for (int k = 0; k < 2; k++) {
    portENTER_CRITICAL(&s_neoMux);
    ws2812Send(0, g, 0);
    portEXIT_CRITICAL(&s_neoMux);
    delayMicroseconds(300); // WS2812 latch after data
  }
#else
  (void)enabled; (void)level;
#endif
}

/* Mark 1.26: speaker owned solely by sound.cpp tone task (queue,
 * attach-once LEDC ch5, guaranteed silence after every note). The
 * Mark 1.25 poll-based stop here starved inside feature loops, so a
 * 30 ms click stayed ON continuously -> buzzer + freeze/restart. */

/* Mark 1.33: lift boot caps + raise CPU 160->240 once stable.
 * Called from loop() (menu) AND from common feature polls
 * (updateStatusBar / nav-edge / exit poll), so entering a feature
 * within the stable window no longer leaves it at 160 MHz capped
 * for the whole feature, and a brownout boot recovers fully after
 * its longer stable window instead of staying low-power all session. */
void powerStableTick() {
#if defined(BOARD_NM_CYD_C5)
  /* Reaudit 2/3: staggered cap lift, one load step per stage
   * (~300 ms apart, driven by repeated ticks from menu/feature/
   * Settings/About/TouchCal loops) instead of CPU + brightness +
   * NeoPixel + TX all stepping in the same instant mid-TX.
   * Stage 0 wait stable -> 1 CPU -> 2 brightness ramp from the
   * CURRENT applied value -> 3 NeoPixel -> 4 TX restore (last). */
  static uint8_t s_liftStage = 0;
  static uint32_t s_liftNextMs = 0;
  if (s_liftStage == 0) {
    if (!s_powerCapsActive || s_menuStableSinceMs == 0) return;
    const uint32_t needMs = s_lowPowerBoot ? 8000u : 2000u;
    if ((uint32_t)(millis() - s_menuStableSinceMs) < needMs) return;
    s_powerCapsActive = false; // setters uncapped from here on
    setCpuFrequencyMhz(240);
    s_liftStage = 1;
    s_liftNextMs = millis() + 300;
    Serial.printf("[boot] stable: caps lifting, cpu=%uMHz\n",
                  (unsigned)getCpuFrequencyMhz());
    return;
  }
  if (s_liftStage >= 4 || (int32_t)(millis() - s_liftNextMs) < 0) return;
  s_liftNextMs = millis() + 300;
  if (s_liftStage == 1) {
    const uint8_t tgt = settings().brightness < 40 ? 40 : settings().brightness;
    // Ramp from current applied value (was fixed 80: a visible dip
    // when the cap had allowed 128, or a step when it had not).
    for (int bl = s_currentBrightness; bl < tgt; bl += 16) {
      setBrightness((uint8_t)bl); delay(10);
    }
    setBrightness(tgt);
  } else if (s_liftStage == 2) {
    neoPixelApply(settings().neopixelEnabled, settings().neopixelBrightness);
  } else { // stage 3: TX power back up last, alone
    wifiTxPowerRestore();
    Serial.println("[boot] stable: caps lifted (staggered)");
  }
  s_liftStage++;
#endif
}

/* Mark 1.2 diagnostic: on-screen boot stage. Last visible stage = hang point. */
static void bootStage(const char* stage) {
  // Mark 1.20: diagnostic red banner removed (touch proven 1.19);
  // stage kept on Serial only. NeoPixel ladder still marks boot steps.
  Serial.printf("[boot] stage: %s\n", stage);
}

bool feature_exit_requested = false;


int current_menu_index = 0;
bool is_main_menu = false;

const int NUM_SUBMENU_ITEMS = 12;
const char *submenu_items[NUM_SUBMENU_ITEMS] = {
    "Packet Monitor",
    "Beacon Spammer",
    "WiFi Deauther",
    "Probe Request Flood",
    "Deauth Detector",
    "WiFi Scanner",
    "Captive Portal",
    "Hidden SSID Revealer",
    "WPS Scanner",
    "ARP Scanner",
    "Karma Attack",
    "Back to Main Menu"};

// WiFi submenu is split across two pages (features after Hidden SSID on page 2).
// Bottom row: icon | Main Menu                 Next/Prev Page | icon
static constexpr int WIFI_PAGE0_FEATURES = 8;
static constexpr int WIFI_PAGE1_FEATURES = 3;
static int wifi_submenu_page = 0;

const char *wifi_page0_items[WIFI_PAGE0_FEATURES] = {
    "Packet Monitor",
    "Beacon Spammer",
    "WiFi Deauther",
    "Probe Request Flood",
    "Deauth Detector",
    "WiFi Scanner",
    "Captive Portal",
    "Hidden SSID Revealer"};

const char *wifi_page1_items[WIFI_PAGE1_FEATURES] = {
    "WPS Scanner",
    "ARP Scanner",
    "Karma Attack"};

// Bluetooth submenu uses the same paged footer layout as WiFi.
static constexpr int BT_PAGE0_FEATURES = 8;
static constexpr int BT_PAGE1_FEATURES = 1;
static int bluetooth_submenu_page = 0;

const char *bluetooth_page0_items[BT_PAGE0_FEATURES] = {
    "BLE Jammer",
    "BLE Spoofer",
    "Sour Apple",
    "AirTag Spoofer",
    "AirTag Sniffer",
    "Sniffer",
    "BLE Scanner",
    "BLE Rubber Ducky"};

const char *bluetooth_page1_items[BT_PAGE1_FEATURES] = {
    "Skimmer Detect"};

static FeatureUI::Button s_pagedFooterBtns[2];
static int s_pagedFooterFocus = -1;  // 0=back, 1=page btn, -1=none

const int nrf_NUM_SUBMENU_ITEMS = 7;
const char *nrf_submenu_items[nrf_NUM_SUBMENU_ITEMS] = {
    "Scanner",
    "Proto Kill",
    "ESB Sniffer",
    "ESB Replay",
    "MouseJack Scan",
    "MouseJack Inject",
    "Back to Main Menu"};

const int subghz_NUM_SUBMENU_ITEMS = 6;
const char *subghz_submenu_items[subghz_NUM_SUBMENU_ITEMS] = {
    "Replay Attack",
    "SubGHz Jammer",
    "De Bruijn / Brute",
    "Jamming Detector",
    "Saved Profile",
    "Back to Main Menu"};

const int tools_NUM_SUBMENU_ITEMS = 7;
const char *tools_submenu_items[tools_NUM_SUBMENU_ITEMS] = {
    "Serial Monitor",
    "Update Firmware",
    "Touch Calibrate",
    "Touch Test",
    "SD File Manager",
    "System Monitor",
    "Back to Main Menu"};

static constexpr uint8_t OTHER_LAYER_HOME = 0;
static constexpr uint8_t OTHER_LAYER_IR   = 1;
static constexpr uint8_t OTHER_LAYER_RFID = 2;
static constexpr uint8_t OTHER_LAYER_GPS  = 3;

const int other_NUM_SUBMENU_ITEMS = 4;
static constexpr int OTHER_GRID_COLS = 2;
const char *other_submenu_items[other_NUM_SUBMENU_ITEMS] = {
    "IR Remote",
    "RFID/NFC",
    "GPS",
    "Main Menu"};

const int rfid_NUM_SUBMENU_ITEMS = 9;
const char *rfid_submenu_items[rfid_NUM_SUBMENU_ITEMS] = {
    "Card Reader",
    "Card Clone",
    "Erase",
    "Dump",
    "Decode Access",
    "Jam Reader",
    "Tag Disrupt",
    "Disrupt Emulate",
    "Back to Main Menu"};

const int gps_NUM_SUBMENU_ITEMS = 3;
const char *gps_submenu_items[gps_NUM_SUBMENU_ITEMS] = {
    "Wardriver",
    "Satellite Scanner",
    "Back to Main Menu"};

const int ir_NUM_SUBMENU_ITEMS = 5; // Mark 1.0.0 +Mortal TV-B-Gone
const char *ir_submenu_items[ir_NUM_SUBMENU_ITEMS] = {
    "Record",
    "Saved Profile",
    "Universal Controller",
    "Mortal TV-B-Gone",
    "Back to Main Menu"};

const int about_NUM_SUBMENU_ITEMS = 1;
const char *about_submenu_items[about_NUM_SUBMENU_ITEMS] = {
    "Back to Main Menu"};

const int setting_NUM_SUBMENU_ITEMS = 1;
const char *setting_submenu_items[setting_NUM_SUBMENU_ITEMS] = {
    "Back to Main Menu"};

int current_submenu_index = 0;
bool in_sub_menu = false;
int last_submenu_index = -1;
bool submenu_initialized = false;
uint8_t other_layer = OTHER_LAYER_HOME;
int last_other_menu_index = -1;
bool other_menu_grid_initialized = false;

const char **active_submenu_items = nullptr;
int active_submenu_size = 0;

const unsigned char *wifi_submenu_icons[NUM_SUBMENU_ITEMS] = {
    bitmap_icon_wifi,
    bitmap_icon_antenna,
    bitmap_icon_wifi_jammer,
    bitmap_icon_Skull_3,
    bitmap_icon_eye2,
    bitmap_icon_jammer,
    bitmap_icon_bash,
    bitmap_icon_eye_blind,
    bitmap_icon_key,
    bitmap_icon_list,
    bitmap_icon_devil,
    bitmap_icon_go_back
};

const unsigned char *wifi_page0_icons[WIFI_PAGE0_FEATURES] = {
    bitmap_icon_wifi,
    bitmap_icon_antenna,
    bitmap_icon_wifi_jammer,
    bitmap_icon_Skull_3,
    bitmap_icon_eye2,
    bitmap_icon_jammer,
    bitmap_icon_bash,
    bitmap_icon_eye_blind
};

const unsigned char *wifi_page1_icons[WIFI_PAGE1_FEATURES] = {
    bitmap_icon_key,
    bitmap_icon_list,
    bitmap_icon_devil
};

const unsigned char *bluetooth_page0_icons[BT_PAGE0_FEATURES] = {
    bitmap_icon_ble_jammer,
    bitmap_icon_spoofer,
    bitmap_icon_apple,
    bitmap_icon_tags,
    bitmap_icon_magnifying_glass,
    bitmap_icon_analyzer,
    bitmap_icon_graph,
    bitmap_icon_rubber_ducky
};

const unsigned char *bluetooth_page1_icons[BT_PAGE1_FEATURES] = {
    bitmap_icon_Wireless_4
};

const unsigned char *nrf_submenu_icons[nrf_NUM_SUBMENU_ITEMS] = {
    bitmap_icon_scanner,
    bitmap_icon_kill,
    bitmap_icon_analyzer,
    bitmap_icon_follow,
    bitmap_icon_magnifying_glass,
    bitmap_icon_key,
    bitmap_icon_go_back
};

const unsigned char *subghz_submenu_icons[subghz_NUM_SUBMENU_ITEMS] = {
    bitmap_icon_antenna,
    bitmap_icon_no_signal,
    bitmap_icon_graph_self_loop,
    bitmap_icon_Voice_Id,
    bitmap_icon_list,
    bitmap_icon_go_back
};

const unsigned char *tools_submenu_icons[tools_NUM_SUBMENU_ITEMS] = {
    bitmap_icon_bash,
    bitmap_icon_follow,
    bitmap_icon_undo,
    bitmap_icon_undo,
    bitmap_icon_sdcard,
    bitmap_icon_tools,
    bitmap_icon_go_back
};

const unsigned char *other_submenu_icons[other_NUM_SUBMENU_ITEMS] = {
    bitmap_icon_led,
    bitmap_icon_rfid_chip,
    bitmap_icon_satellite,
    bitmap_icon_go_back
};

const unsigned char *rfid_submenu_icons[rfid_NUM_SUBMENU_ITEMS] = {
    bitmap_icon_magnifying_glass,
    bitmap_icon_follow,
    bitmap_icon_recycle,
    bitmap_icon_dot_matrix,
    bitmap_icon_key,
    bitmap_icon_kill,
    bitmap_icon_flash,
    bitmap_icon_devil,
    bitmap_icon_go_back
};

const unsigned char *gps_submenu_icons[gps_NUM_SUBMENU_ITEMS] = {
    bitmap_icon_satellite,
    bitmap_icon_satellite_dish,
    bitmap_icon_go_back
};

const unsigned char *ir_submenu_icons[ir_NUM_SUBMENU_ITEMS] = {
    bitmap_icon_led,
    bitmap_icon_list,
    bitmap_icon_remote_control,
    bitmap_icon_power,
    bitmap_icon_go_back
};

const unsigned char *about_submenu_icons[about_NUM_SUBMENU_ITEMS] = {
    bitmap_icon_go_back
};

const unsigned char *setting_submenu_icons[setting_NUM_SUBMENU_ITEMS] = {
    bitmap_icon_go_back
};

const unsigned char **active_submenu_icons = nullptr;

static int wifiFeatureCount() {
    return (wifi_submenu_page == 0) ? WIFI_PAGE0_FEATURES : WIFI_PAGE1_FEATURES;
}

static int bluetoothFeatureCount() {
    return (bluetooth_submenu_page == 0) ? BT_PAGE0_FEATURES : BT_PAGE1_FEATURES;
}

static int pagedFeatureCount() {
    if (current_menu_index == 4) {
        return bluetoothFeatureCount();
    }
    return wifiFeatureCount();
}

static int* pagedSubmenuPage() {
    return (current_menu_index == 4) ? &bluetooth_submenu_page : &wifi_submenu_page;
}

// Bottom row: [icon | Main Menu] ........ [Next/Prev Page | icon]
static int pagedBackBtnIndex() {
    return pagedFeatureCount();
}

static int pagedPageBtnIndex() {
    return pagedFeatureCount() + 1;
}

static int pagedNavRowY() {
    return tft.height() - 30;
}

static const char* pagedPageBtnLabel() {
    return (*pagedSubmenuPage() == 0) ? "Next Page" : "Prev Page";
}

static const unsigned char* pagedPageBtnIcon() {
    return (*pagedSubmenuPage() == 0) ? bitmap_icon_navigate_right : bitmap_icon_navigate_left;
}

static void layoutPagedFooterButtons() {
    const int y = pagedNavRowY();
    const int mid = tft.width() / 2;
    s_pagedFooterBtns[0] = {
        8, (int16_t)y, 104, 26,
        "Main Menu", FeatureUI::ButtonStyle::Secondary, false};
    s_pagedFooterBtns[1] = {
        128, (int16_t)y, 104, 26,
        pagedPageBtnLabel(), FeatureUI::ButtonStyle::Secondary, false};
}

static void drawPagedFooterButtons() {
    layoutPagedFooterButtons();
    const int y=pagedNavRowY();
    MortalUI::gridBg(y,y+28);
    FeatureUI::drawButtonRect(8,y,104,26,"< MAIN",s_pagedFooterFocus==0?FeatureUI::ButtonStyle::Primary:FeatureUI::ButtonStyle::Secondary);
    FeatureUI::drawButtonRect(128,y,104,26,*pagedSubmenuPage()==0?"NEXT >":"< PREV",s_pagedFooterFocus==1?FeatureUI::ButtonStyle::Primary:FeatureUI::ButtonStyle::Secondary);
}
static void applyWifiSubmenuPage() {
    if (wifi_submenu_page == 0) {
        active_submenu_items = wifi_page0_items;
        active_submenu_icons = wifi_page0_icons;
    } else {
        active_submenu_items = wifi_page1_items;
        active_submenu_icons = wifi_page1_icons;
    }
    active_submenu_size = wifiFeatureCount() + 2;
    if (current_submenu_index >= active_submenu_size) {
        current_submenu_index = 0;
    }
    s_pagedFooterFocus = -1;
    last_submenu_index = -1;
    submenu_initialized = false;
}

static void applyBluetoothSubmenuPage() {
    if (bluetooth_submenu_page == 0) {
        active_submenu_items = bluetooth_page0_items;
        active_submenu_icons = bluetooth_page0_icons;
    } else {
        active_submenu_items = bluetooth_page1_items;
        active_submenu_icons = bluetooth_page1_icons;
    }
    active_submenu_size = bluetoothFeatureCount() + 2;
    if (current_submenu_index >= active_submenu_size) {
        current_submenu_index = 0;
    }
    s_pagedFooterFocus = -1;
    last_submenu_index = -1;
    submenu_initialized = false;
}

void updateActiveSubmenu() {
    switch (current_menu_index) {
        case 0:
            wifi_submenu_page = 0;
            current_submenu_index = 0;
            applyWifiSubmenuPage();
            break;
        case 1:
            active_submenu_items = nrf_submenu_items;
            active_submenu_size = nrf_NUM_SUBMENU_ITEMS;
            active_submenu_icons = nrf_submenu_icons;
            break;
        case 2:
            if (other_layer == OTHER_LAYER_HOME) {
                active_submenu_items = other_submenu_items;
                active_submenu_size = other_NUM_SUBMENU_ITEMS;
                active_submenu_icons = other_submenu_icons;
            } else if (other_layer == OTHER_LAYER_IR) {
                active_submenu_items = ir_submenu_items;
                active_submenu_size = ir_NUM_SUBMENU_ITEMS;
                active_submenu_icons = ir_submenu_icons;
            } else if (other_layer == OTHER_LAYER_RFID) {
                active_submenu_items = rfid_submenu_items;
                active_submenu_size = rfid_NUM_SUBMENU_ITEMS;
                active_submenu_icons = rfid_submenu_icons;
            } else if (other_layer == OTHER_LAYER_GPS) {
                active_submenu_items = gps_submenu_items;
                active_submenu_size = gps_NUM_SUBMENU_ITEMS;
                active_submenu_icons = gps_submenu_icons;
            } else {
                active_submenu_items = other_submenu_items;
                active_submenu_size = other_NUM_SUBMENU_ITEMS;
                active_submenu_icons = other_submenu_icons;
            }
            break;
        case 3:
            active_submenu_items = nullptr;
            active_submenu_size = 0;
            active_submenu_icons = nullptr;
            break;
        case 4:
            bluetooth_submenu_page = 0;
            current_submenu_index = 0;
            applyBluetoothSubmenuPage();
            break;
        case 5:
            active_submenu_items = subghz_submenu_items;
            active_submenu_size = subghz_NUM_SUBMENU_ITEMS;
            active_submenu_icons = subghz_submenu_icons;
            break;
        case 6:
            active_submenu_items = tools_submenu_items;
            active_submenu_size = tools_NUM_SUBMENU_ITEMS;
            active_submenu_icons = tools_submenu_icons;
            break;
        case 7:
            active_submenu_items = nullptr;
            active_submenu_size = 0;
            active_submenu_icons = nullptr;
            break;

        default:
            active_submenu_items = nullptr;
            active_submenu_size = 0;
            active_submenu_icons = nullptr;
            break;
    }
}

static bool touchButtonInputEnabled = false;
static bool touchButtonCueDrawn = false;
static bool s_touchNavLabelsConfigured = false;
static bool s_touchNavHeld[5] = {false, false, false, false, false};
#if HAS_PCF8574_BUTTONS
static bool s_pcfButtonLastState[8] = {true, true, true, true, true, true, true, true};
#endif
static FeatureUI::Button s_touchNavBtns[5];
static const char* s_touchNavLabels[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
static constexpr int16_t TOUCH_NAV_BAR_H = (FeatureUI::FOOTER_H * 4) / 5;  // 20% shorter than footer

static int touchNavPinForIndex(int idx) {
  switch (idx) {
    case 0: return BTN_LEFT;
    case 1: return BTN_DOWN;
    case 2: return BTN_SELECT;
    case 3: return BTN_UP;
    case 4: return BTN_RIGHT;
    default: return -1;
  }
}

void setTouchButtonInputEnabled(bool enabled) {
  if (touchButtonInputEnabled != enabled) {
    touchButtonCueDrawn = false;
    if (!enabled) {
      for (int i = 0; i < 5; ++i) {
        s_touchNavLabels[i] = nullptr;
      }
      s_touchNavLabelsConfigured = false;
      for (int i = 0; i < 5; ++i) {
        s_touchNavHeld[i] = false;
      }
    }
  }
  touchButtonInputEnabled = enabled;
#if TOUCH_BUTTON_CUE_ENABLED
  // Mark 1.30: do NOT draw the bottom bar here. This runs at feature
  // setup start, before the page itself, so the button bar appeared
  // first and the page loaded after it (unprofessional). The bar is
  // drawn by maintainTouchNavBar()/drawTouchButtonCue() once the
  // feature loop/page is up, so page + bar arrive together.
  (void)enabled;
#endif
}

bool featureHasTouchNavBar() {
#if TOUCH_BUTTON_CUE_ENABLED
  return touchButtonInputEnabled && feature_active;
#else
  return false;
#endif
}

void setTouchNavLabels(const char* left, const char* down, const char* center,
                       const char* up, const char* right) {
  s_touchNavLabels[0] = left;
  s_touchNavLabels[1] = down;
  s_touchNavLabels[2] = center;
  s_touchNavLabels[3] = up;
  s_touchNavLabels[4] = right;
  s_touchNavLabelsConfigured = true;
  invalidateTouchButtonCue();
}

void invalidateTouchButtonCue() {
  touchButtonCueDrawn = false;
}

void resetTouchNavHeldState() {
  for (int i = 0; i < 5; ++i) {
    s_touchNavHeld[i] = false;
  }
}

void redrawTouchButtonBar() {
  invalidateTouchButtonCue();
  drawTouchButtonCue();
}

static void layoutTouchNavBtns() {
  const int barY = tft.height() - TOUCH_NAV_BAR_H;
  const int barH = TOUCH_NAV_BAR_H;
  const int totalW = tft.width();
  const int cellW = totalW / 5;

  for (int i = 0; i < 5; ++i) {
    const int x = i * cellW;
    const int w = (i == 4) ? (totalW - x) : cellW;
    s_touchNavBtns[i] = {
      (int16_t)x, (int16_t)barY, (int16_t)w, (int16_t)barH,
      nullptr, FeatureUI::ButtonStyle::Secondary, false};
  }
}

static String fitTouchNavLabel(const char* label, int maxWidth) {
  if (!label || !label[0]) {
    return String();
  }
  String out = label;
  if (tft.textWidth(out) <= maxWidth) {
    return out;
  }
  while (out.length() > 1 && tft.textWidth(out + "...") > maxWidth) {
    out.remove(out.length() - 1);
  }
  return out + "...";
}

static void drawTouchNavBar() {
  static const unsigned char* kIcons[5] = {
    bitmap_icon_LEFT,
    bitmap_icon_DOWN,
    bitmap_icon_go_back,
    bitmap_icon_UP,
    bitmap_icon_RIGHT,
  };
  constexpr int kIconSize = 16;

  const int barY = tft.height() - TOUCH_NAV_BAR_H;
  const int barH = TOUCH_NAV_BAR_H;
  const int barW = tft.width();

  layoutTouchNavBtns();

  MortalUI::gridBg(barY,barY+barH);
  tft.drawFastHLine(0, barY, barW, GREEN);
  tft.drawFastHLine(0, barY+1, 80, MortalUI::CYAN); tft.drawFastHLine(barW-80, barY+1, 80, MortalUI::YELLOW);

  for (int i = 0; i < 5; ++i) {
    const auto& b = s_touchNavBtns[i];
    if (i > 0) {
      tft.drawFastVLine(b.x, barY + 3, barH - 6, UI_LINE);
    }

    if (s_touchNavLabels[i] && s_touchNavLabels[i][0]) {
      tft.setTextDatum(MC_DATUM);
      const uint16_t txtColor = (i == 2) ? UI_ICON : UI_TEXT;
      tft.setTextColor(txtColor, UI_BG);
      const String fit = fitTouchNavLabel(s_touchNavLabels[i], b.w - 8);
      tft.drawString(fit, b.x + b.w / 2, b.y + b.h / 2, 1);
    } else {
      const int ix = b.x + (b.w - kIconSize) / 2;
      const int iy = b.y + (b.h - kIconSize) / 2;
      const bool inactiveSlot = s_touchNavLabelsConfigured && !s_touchNavLabels[i];
      const unsigned char* icon = inactiveSlot ? bitmap_icon_dots : kIcons[i];
      const uint16_t iconColor = inactiveSlot ? UI_DIM_TEXT : ((i == 2) ? UI_ICON : UI_TEXT);
      tft.drawBitmap(ix, iy, icon, kIconSize, kIconSize, iconColor);
    }
  }

  tft.setTextDatum(TL_DATUM);
  tft.setTextFont(1);
  tft.setTextSize(1);
  tft.setTextColor(UI_TEXT, FEATURE_BG);
}

void maintainTouchNavBar() {
#if TOUCH_BUTTON_CUE_ENABLED
  if (!touchButtonInputEnabled || !feature_active || touchButtonCueDrawn) {
    return;
  }
  drawTouchNavBar();
  touchButtonCueDrawn = true;
#endif
}

void featureClearContent(uint16_t color) {
  const int bottom = touchNavContentBottomY();
  if (bottom > 0) {
    tft.fillRect(0, 0, tft.width(), bottom, color);
  } else {
    tft.fillScreen(color);
  }
}

int16_t touchNavReservedHeight() {
#if TOUCH_BUTTON_CUE_ENABLED
  if (touchButtonInputEnabled && feature_active) {
    return TOUCH_NAV_BAR_H;
  }
#endif
  return 0;
}

int16_t touchNavContentBottomY() {
  return (int16_t)(tft.height() - touchNavReservedHeight());
}

void drawTouchButtonCue() {
#if TOUCH_BUTTON_CUE_ENABLED
  if (!touchButtonInputEnabled || !feature_active) {
    return;
  }
  drawTouchNavBar();
  touchButtonCueDrawn = true;
#endif
}

static int touchNavIndexForPin(int buttonPin) {
  for (int i = 0; i < 5; ++i) {
    if (touchNavPinForIndex(i) == buttonPin) {
      return i;
    }
  }
  return -1;
}

static bool isTouchNavSlotDown(int idx) {
  if (idx < 0 || !feature_active || !touchButtonInputEnabled) {
    return false;
  }

  int x = 0;
  int y = 0;
  if (!readTouchXYDismiss(x, y)) {
    return false;
  }

  layoutTouchNavBtns();

  const int stripTop = tft.height() - TOUCH_NAV_BAR_H;
  if (y < stripTop) {
    return false;
  }

  return FeatureUI::hit(s_touchNavBtns, 5, x, y) == idx;
}

bool isPhysicalButtonPressed(int buttonPin) {
#if HAS_PCF8574_BUTTONS
  if (getPcf8574Address() != 0) {
    return !pcf.digitalRead(buttonPin);
  }
#endif
  return false;
}

bool isTouchNavButtonPressed(int buttonPin) {
  const int idx = touchNavIndexForPin(buttonPin);
  if (idx < 0) {
    return false;
  }
  return isTouchNavSlotDown(idx);
}

bool isButtonPressed(int buttonPin) {
  if (isPhysicalButtonPressed(buttonPin)) {
    return true;
  }
  return isTouchNavButtonPressed(buttonPin);
}

bool isTouchNavButtonPressedEdge(int buttonPin) {
  powerStableTick(); // Mark 1.33 feature entered early still raises CPU
  if (!feature_active || !touchButtonInputEnabled) {
    return false;
  }

  const int navIdx = touchNavIndexForPin(buttonPin);
  if (navIdx < 0) {
    return false;
  }

  const bool down = isTouchNavSlotDown(navIdx);
  const bool edge = down && !s_touchNavHeld[navIdx];
  s_touchNavHeld[navIdx] = down;
  if (edge) { // Mark 1.31 sound on every nav click (centre=Back)
    soundPlay(navIdx == 2 ? SoundFx::Back : SoundFx::Move);
  }
  return edge;
}

bool isButtonPressedEdge(int buttonPin) {
#if HAS_PCF8574_BUTTONS
  if (getPcf8574Address() != 0) {
    const int idx = buttonPin % 8;
    const bool cur = pcf.digitalRead(buttonPin);
    const bool edge = !cur && s_pcfButtonLastState[idx];
    s_pcfButtonLastState[idx] = cur;
    if (edge) {
      return true;
    }
  }
#endif

  return isTouchNavButtonPressedEdge(buttonPin);
}

bool featureExitButtonPressed() {
  powerStableTick(); // Mark 1.33
  const bool pressed =
      isPhysicalButtonPressed(BTN_SELECT) || isTouchNavButtonPressed(BTN_SELECT);
  static bool s_exitHeld = false; // Mark 1.31 edge latch: one Back per press
  if (pressed && !s_exitHeld) soundPlay(SoundFx::Back);
  s_exitHeld = pressed;
  return pressed;
}

static void showFeatureUnavailable(const char* featureName, const char* requirement) {
  feature_active = false;
  feature_exit_requested = false;
  showNotification(featureName, requirement);
  delay(250);
}

static void runBleDuckyFeature() {
#if FEATURE_BLE_DUCKY
  current_submenu_index = 7; // reaudit 8: Ducky is BT page0 index 7 (was 5 = Sniffer)
  in_sub_menu = true;
  feature_active = true;
  feature_exit_requested = false;
  Ducky::setup(); // deferred from boot (Mark 1.2)
  Ducky::enter();
  while (current_submenu_index == 7 && !feature_exit_requested) {
      current_submenu_index = 7;
      in_sub_menu = true;
      Ducky::loop();
  }

  Ducky::exit();
  if (feature_exit_requested) {
      in_sub_menu = true;
      is_main_menu = false;
      submenu_initialized = false;
      feature_active = false;
      feature_exit_requested = false;
      waitTouchLift(); // Mark 1.22
      displaySubmenu();
  }
#else
  showFeatureUnavailable("BLE Rubber Ducky", "This feature requires ESP32-S3.");
#endif
}

/* Mark 1.10 ROOT CAUSE (serial log + addr2line): this was
 * `= readBatteryVoltage()`, a global initializer running in
 * _GLOBAL__sub_I_tft during static init, before setup(). On
 * NM-CYD-C5 BATTERY_ADC_PIN is -1, so analogReadMilliVolts(255)
 * crashed in __analogInit (periman "Invalid pin: 255", Load access
 * fault) every boot — the white-screen reboot loop in 1.7/1.8/1.9.
 * Initialise to 0; setup() reads the real value. */
float currentBatteryVoltage = 0.0f;
unsigned long last_interaction_time = 0;

int last_menu_index = -1;
bool menu_initialized = false;

const int COLUMN_WIDTH = 120;
const int X_OFFSET_LEFT = 10;
const int X_OFFSET_RIGHT = X_OFFSET_LEFT + COLUMN_WIDTH;
const int Y_START = 30;
const int Y_SPACING = 75;

void displayPagedSubmenu();

// Last submenu item ("Back to Main Menu") is pinned to the bottom of the screen.
// Big Bruce-like rows for resistive touch: fewer items = taller rows.
/* Shared submenu geometry: drawing AND touch hit-testing must use
 * these helpers only. Paged menus (WiFi/Bluetooth) use one fixed
 * spacing on BOTH pages: page 2 has fewer features, and letting the
 * spacing grow there (42) while touch hardcoded 27 px/row made
 * every page-2 tap land on the wrong row (page 1 drifted 2 px/row,
 * 14 px by the last row). */
static constexpr int kSubmenuTopY = 58;
static constexpr int kSubmenuRowX = 8;
static constexpr int kSubmenuRowW = 224;
static int submenuSpacing() {
  if (current_menu_index == 0 || current_menu_index == 4) return 29; // paged: fixed, both pages
  int n = active_submenu_size;
  if (n <= 5) return 42; if (n == 6) return 38; if (n == 7) return 34;
  if (n == 8) return 29;
  return 26;
}
static int submenuRowH() { return submenuSpacing() - 3; }
static int submenuItemY(int index) { return kSubmenuTopY + index * submenuSpacing(); }
static bool submenuRowHit(int index, int x, int y) {
  const int y0 = submenuItemY(index);
  return x >= kSubmenuRowX && x < kSubmenuRowX + kSubmenuRowW &&
         y >= y0 && y < y0 + submenuRowH();
}
static const char* submenuTitle() {
  if (current_menu_index==0) return "WIFI";
  if (current_menu_index==1) return "2.4 GHZ";
  if (current_menu_index==4) return "BLUETOOTH";
  if (current_menu_index==5) return "SUBGHZ";
  if (current_menu_index==6) return "TOOLS";
  if (current_menu_index==2) {
    if (other_layer==OTHER_LAYER_IR) return "IR REMOTE";
    if (other_layer==OTHER_LAYER_RFID) return "RFID / NFC";
    if (other_layer==OTHER_LAYER_GPS) return "GPS";
    return "MODULES";
  }
  return "MORTAL DIV";
}
static void drawSubmenuRow(int i,bool selected){
  const int y=submenuItemY(i); const bool isBack=(i==active_submenu_size-1);
  MortalUI::gridBg(y,y+submenuSpacing());
  MortalUI::panel(kSubmenuRowX,y,kSubmenuRowW,submenuRowH(),selected);
  uint16_t ic=selected?GREEN:((i%3==0)?MortalUI::CYAN:(i%3==1)?GREEN:MortalUI::YELLOW);
  if(isBack) ic=MortalUI::YELLOW;
  tft.drawBitmap(16,y+(submenuRowH()-16)/2,active_submenu_icons[i],16,16,ic);
  tft.setTextFont(2); tft.setTextSize(1);
  tft.setTextColor(selected?GREEN:UI_TEXT,selected?0x0145:MortalUI::PANEL);
  tft.setCursor(40,y+(submenuRowH()-16)/2); tft.print(active_submenu_items[i]);
  tft.setTextFont(1); tft.setTextColor(selected?MortalUI::CYAN:UI_DIM_TEXT,selected?0x0145:MortalUI::PANEL);
  char n[4]; snprintf(n,sizeof(n),"%02d",i+1); tft.setCursor(208,y+(submenuRowH()-8)/2); tft.print(n);
}

void displaySubmenu() {
    setTouchButtonInputEnabled(false);
    if (current_menu_index == 0 || current_menu_index == 4) { displayPagedSubmenu(); return; }
    menu_initialized=false; last_menu_index=-1;
    tft.startWrite();
    const bool fullRedraw=!submenu_initialized;
    if(!submenu_initialized){
      MortalUI::gridBg(); MortalUI::header(submenuTitle(),"SELECT MODULE // TAP OR SCROLL");
      for(int i=0;i<active_submenu_size;i++) drawSubmenuRow(i,i==current_submenu_index);
      submenu_initialized=true; last_submenu_index=current_submenu_index;
    } else if(last_submenu_index!=current_submenu_index){
      if(last_submenu_index>=0) drawSubmenuRow(last_submenu_index,false);
      drawSubmenuRow(current_submenu_index,true);
      last_submenu_index=current_submenu_index;
    }
    drawStatusBar(currentBatteryVoltage,fullRedraw);
    tft.endWrite();
}
static void tickMenuSkull() {
  // Mark 1.23: skull icon animates wherever it appears (WiFi submenu idx 3)
  static uint32_t lastMs = 0; static bool alt = false;
  if (!in_sub_menu || current_menu_index != 0 || !submenu_initialized || wifi_submenu_page != 0) return; // Mark 1.24 page guard
  if (millis() - lastMs < 520) return; // Mark 1.33 skull slower (was 340)
  lastMs = millis(); alt = !alt;
  const int yPos = submenuItemY(3);
  tft.fillRect(16, yPos+4, 16, 16, MortalUI::PANEL);
  tft.drawBitmap(16, yPos+4, alt ? bitmap_icon_Skull_4 : bitmap_icon_Skull_3, 16, 16,
                 current_submenu_index == 3 ? UI_ICON : UI_TEXT);
}
void displayPagedSubmenu() {
    menu_initialized=false; last_menu_index=-1;
    const int featureCount=pagedFeatureCount();
    tft.startWrite(); const bool fullRedraw=!submenu_initialized;
    if(!submenu_initialized){
      MortalUI::gridBg();
      MortalUI::header(submenuTitle(), *pagedSubmenuPage()==0?"PAGE 1 // SELECT MODULE":"PAGE 2 // SELECT MODULE");
      // temporarily size for row helper back-detection
      int saved=active_submenu_size; active_submenu_size=featureCount+1;
      for(int i=0;i<featureCount;i++) drawSubmenuRow(i,i==current_submenu_index);
      active_submenu_size=saved;
      s_pagedFooterFocus=-1; drawPagedFooterButtons(); submenu_initialized=true; last_submenu_index=current_submenu_index;
    } else if(last_submenu_index!=current_submenu_index){
      int saved=active_submenu_size; active_submenu_size=featureCount+1;
      if(last_submenu_index>=0&&last_submenu_index<featureCount) drawSubmenuRow(last_submenu_index,false);
      if(current_submenu_index>=0&&current_submenu_index<featureCount){drawSubmenuRow(current_submenu_index,true);s_pagedFooterFocus=-1;}
      else s_pagedFooterFocus=(current_submenu_index==pagedBackBtnIndex())?0:(current_submenu_index==pagedPageBtnIndex())?1:-1;
      active_submenu_size=saved;
      drawPagedFooterButtons(); last_submenu_index=current_submenu_index;
    }
    drawStatusBar(currentBatteryVoltage,fullRedraw); tft.endWrite();
}
// Mortal DIV new main menu: Bruce-like scrolling list, every category
// separate (no More). Internal indices preserved for feature dispatch.
struct MainEntry{const char* label;const char* sub;const unsigned char* icon;int internal;uint8_t layer;bool directTv;bool directRf=false;};
static const MainEntry kMainEntries[]={
 {"WiFi","2.4 + 5 GHz // 11 tools",bitmap_icon_wifi,0,0,false},
 {"Bluetooth","BLE // 9 tools",bitmap_icon_ble,4,0,false},
 {"2.4GHz","nRF24 // Switch 3",bitmap_icon_scanner,1,0,false},
 {"SubGHz","CC1101 // Switch 4",bitmap_icon_antenna,5,0,false},
 {"RF433","433 OOK/ASK // Switch 5",bitmap_icon_antenna,8,0,false,true},
 {"IR Remote","Infrared // Switch 1",bitmap_icon_remote_control,2,1,false},
 {"Mortal TV-B-Gone","TV power sweep // Switch 1",bitmap_icon_power,2,1,true},
 {"RFID / NFC","PN532 // Switch 2",bitmap_icon_rfid_chip,2,2,false},
 {"GPS","Wardriver + satellites",bitmap_icon_satellite,2,3,false},
 {"Tools","Serial // SD // update",bitmap_icon_tools,6,0,false},
 {"Settings","System // HAT switches",bitmap_icon_setting,3,0,false},
 {"About","Mortal DIV // Built by Nabin",bitmap_icon_about,7,0,false},
};
static constexpr int kMainCount=sizeof(kMainEntries)/sizeof(kMainEntries[0]);
static int s_mainSel=0; static int s_mainScroll=0;
void handleSettingsSubmenuButtons(); void handleSettingsSubmenuButtons(); void handleAboutPage();
static void runTvBgoneDirect(){
  current_menu_index=2; other_layer=OTHER_LAYER_IR; updateActiveSubmenu();
  current_submenu_index=3; in_sub_menu=true; feature_active=true; feature_exit_requested=false;
  waitTouchLift(); IRMortalTvBgone::setup();
  while(!feature_exit_requested){ current_submenu_index=3; in_sub_menu=true; IRMortalTvBgone::loop();
    if(featureExitButtonPressed()) break; }
  IRMortalTvBgone::exit(); feature_active=false; feature_exit_requested=false;
  in_sub_menu=false; submenu_initialized=false; menu_initialized=false; waitTouchLift(); displayMenu();
}
static void runRf433Direct(){
  in_sub_menu=true; feature_active=true; feature_exit_requested=false;
  waitTouchLift(); Rf433::setup();
  while(!feature_exit_requested){ in_sub_menu=true; Rf433::loop();
    if(featureExitButtonPressed()) break; }
  Rf433::exit(); feature_active=false; feature_exit_requested=false;
  in_sub_menu=false; submenu_initialized=false; menu_initialized=false; waitTouchLift(); displayMenu();
}
static void enterMainEntry(int sel){
  s_mainSel=sel; const MainEntry& e=kMainEntries[sel]; current_menu_index=e.internal;
  soundPlay(SoundFx::Select); last_interaction_time=millis();
  if(e.directRf){ runRf433Direct(); return; }
  if(e.directTv){ runTvBgoneDirect(); return; }
  if(e.internal==3){ handleSettingsSubmenuButtons(); return; }
  if(e.internal==7){ handleAboutPage(); return; }
  if(e.internal==2) other_layer=e.layer;
  updateActiveSubmenu(); current_submenu_index=0; in_sub_menu=true; submenu_initialized=false; displaySubmenu();
}
void displayMenu() {
  setTouchButtonInputEnabled(false); applyThemeToPalette(settings().theme);
  submenu_initialized=false; last_submenu_index=-1; other_menu_grid_initialized=false; last_other_menu_index=-1;
  if(s_mainSel<0)s_mainSel=0; if(s_mainSel>=kMainCount)s_mainSel=kMainCount-1;
  const int vis=5; // big rows, resistive-friendly
  if(s_mainSel<s_mainScroll)s_mainScroll=s_mainSel;
  if(s_mainSel>=s_mainScroll+vis)s_mainScroll=s_mainSel-vis+1;
  tft.startWrite(); MortalUI::gridBg();
  // Title block (glitch neon)
  MortalUI::glitchText(12,24,"MORTAL DIV",2);
  tft.setTextFont(1); tft.setTextColor(MortalUI::CYAN,UI_BG); tft.setCursor(13,43); tft.print("MATRIX // NM-CYD-C5 + RF-HAT");
  MortalUI::chip(174,24,"1.0.0",MortalUI::YELLOW);
  tft.drawFastHLine(0,54,240,GREEN); tft.drawFastHLine(0,55,72,MortalUI::CYAN); tft.drawFastHLine(168,55,72,MortalUI::YELLOW);
  for(int v=0;v<vis;v++){int i=s_mainScroll+v; if(i>=kMainCount)break;
    const int y=58+v*44; const bool sel=(i==s_mainSel);
    MortalUI::panel(8,y,224,41,sel);
    uint16_t ic=sel?GREEN:((i%3==0)?MortalUI::CYAN:(i%3==1)?GREEN:MortalUI::YELLOW);
    tft.drawBitmap(16,y+12,kMainEntries[i].icon,16,16,ic);
    tft.setTextFont(2); tft.setTextColor(sel?GREEN:UI_TEXT,sel?0x0145:MortalUI::PANEL); tft.setCursor(40,y+6); tft.print(kMainEntries[i].label);
    tft.setTextFont(1); tft.setTextColor(sel?MortalUI::CYAN:UI_DIM_TEXT,sel?0x0145:MortalUI::PANEL); tft.setCursor(41,y+25); tft.print(kMainEntries[i].sub);
    char n[4]; snprintf(n,sizeof(n),"%02d",i+1); tft.setTextColor(sel?MortalUI::YELLOW:UI_DIM_TEXT,sel?0x0145:MortalUI::PANEL); tft.setCursor(208,y+16); tft.print(n);
  }
  // scrollbar
  tft.fillRect(235,58,3,220,UI_LINE);
  int thumbH=max(24,220*vis/kMainCount); int thumbY=58+(220-thumbH)*s_mainScroll/max(1,kMainCount-vis);
  tft.fillRect(235,thumbY,3,thumbH,GREEN);
  // Big PREV / OPEN / NEXT: no scroll dependence on resistive touch.
  FeatureUI::drawButtonRect(8,282,68,34,"< PREV",FeatureUI::ButtonStyle::Secondary);
  FeatureUI::drawButtonRect(82,282,76,34,"OPEN",FeatureUI::ButtonStyle::Primary);
  FeatureUI::drawButtonRect(164,282,68,34,"NEXT >",FeatureUI::ButtonStyle::Secondary);
  char pg[8]; snprintf(pg,sizeof(pg),"%d/%d",s_mainSel+1,kMainCount);
  tft.setTextFont(1); tft.setTextColor(MortalUI::YELLOW,UI_BG); tft.setCursor(196,44); tft.print(pg);
  menu_initialized=true; last_menu_index=s_mainSel;
  drawStatusBar(currentBatteryVoltage,true); tft.endWrite();
}

void handleWiFiSubmenuButtons() {
    if (isButtonPressed(BTN_UP)) {
        soundPlay(SoundFx::Move); // Mark 1.31
        current_submenu_index = (current_submenu_index - 1 + active_submenu_size) % active_submenu_size;
        last_interaction_time = millis();
        displaySubmenu();
        delay(50) /* Mark 1.28 was 200: enter/exit lag */;
    }

    if (isButtonPressed(BTN_DOWN)) {
        soundPlay(SoundFx::Move); // Mark 1.31
        current_submenu_index = (current_submenu_index + 1) % active_submenu_size;
        last_interaction_time = millis();
        displaySubmenu();
        delay(50) /* Mark 1.28 was 200: enter/exit lag */;
    }

    if (isButtonPressed(BTN_SELECT)) {
        last_interaction_time = millis();
        delay(70);

        // Footer: Next / Prev
        if (current_submenu_index == pagedPageBtnIndex()) {
            wifi_submenu_page = (wifi_submenu_page == 0) ? 1 : 0;
            current_submenu_index = 0;
            applyWifiSubmenuPage();
            displaySubmenu();
            delay(50) /* Mark 1.28 was 200: enter/exit lag */;
            return;
        }

        // Footer: Back to Main Menu
        if (current_submenu_index == pagedBackBtnIndex()) {
            in_sub_menu = false;
            feature_active = false;
            feature_exit_requested = false;
            wifi_submenu_page = 0;
            waitTouchLift(); displayMenu();
            is_main_menu = false;
            return;
        }

        if (wifi_submenu_page == 0 && current_submenu_index == 0) {
            current_submenu_index = 0;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            PacketMonitor::ptmSetup();
            while (current_submenu_index == 0 && !feature_exit_requested) {
                current_submenu_index = 0;
                in_sub_menu = true;
                PacketMonitor::ptmLoop();
                if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            PacketMonitor::exit(); // Mark 1.31 unconditional exit (was: never called)
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }

        if (wifi_submenu_page == 0 && current_submenu_index == 1) {
            current_submenu_index = 1;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            BeaconSpammer::beaconSpamSetup();
            while (current_submenu_index == 1 && !feature_exit_requested) {
                current_submenu_index = 1;
                in_sub_menu = true;
                BeaconSpammer::beaconSpamLoop();
                if (isButtonPressed(BTN_SELECT)) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            BeaconSpammer::exit(); // Mark 1.31 unconditional exit (was: never called)
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }

        if (wifi_submenu_page == 0 && current_submenu_index == 2) {
            current_submenu_index = 2;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            Deauther::deautherSetup();
            while (current_submenu_index == 2 && !feature_exit_requested) {
                current_submenu_index = 2;
                in_sub_menu = true;
                Deauther::deautherLoop();
                if (isButtonPressed(BTN_SELECT)) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            Deauther::exit(); // Mark 1.31 unconditional exit (was: never called)
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }

        if (wifi_submenu_page == 0 && current_submenu_index == 3) {
            current_submenu_index = 3;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            ProbeRequestFlood::probeRequestFloodSetup();
            while (current_submenu_index == 3 && !feature_exit_requested) {
                current_submenu_index = 3;
                in_sub_menu = true;
                ProbeRequestFlood::probeRequestFloodLoop();
                if (isButtonPressed(BTN_SELECT)) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            ProbeRequestFlood::exit(); // Mark 1.31 unconditional exit (was: never called)
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }

        if (wifi_submenu_page == 0 && current_submenu_index == 4) {
            current_submenu_index = 4;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            DeauthDetect::deauthdetectSetup();
            while (current_submenu_index == 4 && !feature_exit_requested) {
                current_submenu_index = 4;
                in_sub_menu = true;
                DeauthDetect::deauthdetectLoop();
                if (featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            DeauthDetect::exit(); // Mark 1.31 unconditional exit (was: never called)
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }

        if (wifi_submenu_page == 0 && current_submenu_index == 5) {
            current_submenu_index = 5;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            WifiScan::wifiscanSetup();
            while (current_submenu_index == 5 && !feature_exit_requested) {
                current_submenu_index = 5;
                in_sub_menu = true;
                WifiScan::wifiscanLoop();
                if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            WifiScan::exit(); // Mark 1.31 unconditional exit (was: never called)
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }
        if (wifi_submenu_page == 0 && current_submenu_index == 6) {
            current_submenu_index = 6;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            CaptivePortal::cportalSetup();
            while (current_submenu_index == 6 && !feature_exit_requested) {
                current_submenu_index = 6;
                in_sub_menu = true;
                CaptivePortal::cportalLoop();
                if (isButtonPressed(BTN_SELECT)) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            CaptivePortal::exit(); // Mark 1.31 unconditional exit (was: never called)
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }
        if (wifi_submenu_page == 0 && current_submenu_index == 7) {
            current_submenu_index = 7;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            HiddenSsidReveal::hiddenSsidSetup();
            while (current_submenu_index == 7 && !feature_exit_requested) {
                current_submenu_index = 7;
                in_sub_menu = true;
                HiddenSsidReveal::hiddenSsidLoop();
                if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            HiddenSsidReveal::exit(); // Mark 1.31 unconditional exit (was: never called)
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }
        if (wifi_submenu_page == 1 && current_submenu_index == 0) {
            current_submenu_index = 0;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            WpsScanner::wpsScannerSetup();
            while (wifi_submenu_page == 1 && current_submenu_index == 0 && !feature_exit_requested) {
                current_submenu_index = 0;
                in_sub_menu = true;
                WpsScanner::wpsScannerLoop();
                if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            WpsScanner::exit(); // Mark 1.31 unconditional exit (was: never called)
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }
        if (wifi_submenu_page == 1 && current_submenu_index == 1) {
            current_submenu_index = 1;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            ArpScanner::arpScannerSetup();
            while (wifi_submenu_page == 1 && current_submenu_index == 1 && !feature_exit_requested) {
                current_submenu_index = 1;
                in_sub_menu = true;
                ArpScanner::arpScannerLoop();
                if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            ArpScanner::exit(); // Mark 1.31 unconditional exit (was: never called)
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }
        if (wifi_submenu_page == 1 && current_submenu_index == 2) {
            current_submenu_index = 2;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            KarmaAttack::karmaSetup();
            while (wifi_submenu_page == 1 && current_submenu_index == 2 && !feature_exit_requested) {
                current_submenu_index = 2;
                in_sub_menu = true;
                KarmaAttack::karmaLoop();
                if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            KarmaAttack::exit(); // Mark 1.31 unconditional exit (was: never called)
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }
    }

    if (!feature_active) {
        int x, y;
        if (!readTouchXY(x, y)) { return; }
        delay(10);

        layoutPagedFooterButtons();
        const int footerHit = FeatureUI::hit(s_pagedFooterBtns, 2, x, y);
        if (footerHit == 0) {
            soundPlay(SoundFx::Back); // Mark 1.31 footer
            // Left: Main Menu
            current_submenu_index = pagedBackBtnIndex();
            last_interaction_time = millis();
            displaySubmenu();
            delay(40) /* Mark 1.28 was 120 */;
            in_sub_menu = false;
            feature_active = false;
            feature_exit_requested = false;
            wifi_submenu_page = 0;
            waitTouchLift(); displayMenu();
            is_main_menu = false;
            return;
        }
        if (footerHit == 1) {
            soundPlay(SoundFx::Move); // Mark 1.31 footer page
            // Right: Next / Prev page
            current_submenu_index = pagedPageBtnIndex();
            last_interaction_time = millis();
            displaySubmenu();
            delay(40) /* Mark 1.28 was 120 */;
            wifi_submenu_page = (wifi_submenu_page == 0) ? 1 : 0;
            current_submenu_index = 0;
            applyWifiSubmenuPage();
            displaySubmenu();
            delay(50) /* Mark 1.28 was 200: enter/exit lag */;
            return;
        }

        const int featureCount = wifiFeatureCount();
        for (int i = 0; i < featureCount; i++) {
            if (submenuRowHit(i, x, y)) {
                current_submenu_index = i;
                last_interaction_time = millis();
                displaySubmenu();
                delay(50) /* Mark 1.28 was 200: enter/exit lag */;

                if (wifi_submenu_page == 0 && current_submenu_index == 0) {
                    current_submenu_index = 0;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    PacketMonitor::ptmSetup();
                    while (current_submenu_index == 0 && !feature_exit_requested) {
                        current_submenu_index = 0;
                        in_sub_menu = true;
                        PacketMonitor::ptmLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    PacketMonitor::exit(); // Mark 1.31 unconditional exit (was: never called)
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (wifi_submenu_page == 0 && current_submenu_index == 1) {
                    current_submenu_index = 1;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    BeaconSpammer::beaconSpamSetup();
                    while (current_submenu_index == 1 && !feature_exit_requested) {
                        current_submenu_index = 1;
                        in_sub_menu = true;
                        BeaconSpammer::beaconSpamLoop();
                        if (isButtonPressed(BTN_SELECT)) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    BeaconSpammer::exit(); // Mark 1.31 unconditional exit (was: never called)
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (wifi_submenu_page == 0 && current_submenu_index == 2) {
                    current_submenu_index = 2;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    Deauther::deautherSetup();
                    while (current_submenu_index == 2 && !feature_exit_requested) {
                        current_submenu_index = 2;
                        in_sub_menu = true;
                        Deauther::deautherLoop();
                        if (isButtonPressed(BTN_SELECT)) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    Deauther::exit(); // Mark 1.31 unconditional exit (was: never called)
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (wifi_submenu_page == 0 && current_submenu_index == 3) {
                    current_submenu_index = 3;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    ProbeRequestFlood::probeRequestFloodSetup();
                    while (current_submenu_index == 3 && !feature_exit_requested) {
                        current_submenu_index = 3;
                        in_sub_menu = true;
                        ProbeRequestFlood::probeRequestFloodLoop();
                        if (isButtonPressed(BTN_SELECT)) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    ProbeRequestFlood::exit(); // Mark 1.31 unconditional exit (was: never called)
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (wifi_submenu_page == 0 && current_submenu_index == 4) {
                    current_submenu_index = 4;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    DeauthDetect::deauthdetectSetup();
                    while (current_submenu_index == 4 && !feature_exit_requested) {
                        current_submenu_index = 4;
                        in_sub_menu = true;
                        DeauthDetect::deauthdetectLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    DeauthDetect::exit(); // Mark 1.31 unconditional exit (was: never called)
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (wifi_submenu_page == 0 && current_submenu_index == 5) {
                    current_submenu_index = 5;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    WifiScan::wifiscanSetup();
                    while (current_submenu_index == 5 && !feature_exit_requested) {
                        current_submenu_index = 5;
                        in_sub_menu = true;
                        WifiScan::wifiscanLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    WifiScan::exit(); // Mark 1.31 unconditional exit (was: never called)
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (wifi_submenu_page == 0 && current_submenu_index == 6) {
                    current_submenu_index = 6;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    CaptivePortal::cportalSetup();
                    while (current_submenu_index == 6 && !feature_exit_requested) {
                        current_submenu_index = 6;
                        in_sub_menu = true;
                        CaptivePortal::cportalLoop();
                        if (isButtonPressed(BTN_SELECT)) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    CaptivePortal::exit(); // Mark 1.31 unconditional exit (was: never called)
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (wifi_submenu_page == 0 && current_submenu_index == 7) {
                    current_submenu_index = 7;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    HiddenSsidReveal::hiddenSsidSetup();
                    while (current_submenu_index == 7 && !feature_exit_requested) {
                        current_submenu_index = 7;
                        in_sub_menu = true;
                        HiddenSsidReveal::hiddenSsidLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    HiddenSsidReveal::exit(); // Mark 1.31 unconditional exit (was: never called)
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (wifi_submenu_page == 1 && current_submenu_index == 0) {
                    current_submenu_index = 0;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    WpsScanner::wpsScannerSetup();
                    while (wifi_submenu_page == 1 && current_submenu_index == 0 && !feature_exit_requested) {
                        current_submenu_index = 0;
                        in_sub_menu = true;
                        WpsScanner::wpsScannerLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    WpsScanner::exit(); // Mark 1.31 unconditional exit (was: never called)
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (wifi_submenu_page == 1 && current_submenu_index == 1) {
                    current_submenu_index = 1;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    ArpScanner::arpScannerSetup();
                    while (wifi_submenu_page == 1 && current_submenu_index == 1 && !feature_exit_requested) {
                        current_submenu_index = 1;
                        in_sub_menu = true;
                        ArpScanner::arpScannerLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    ArpScanner::exit(); // Mark 1.31 unconditional exit (was: never called)
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (wifi_submenu_page == 1 && current_submenu_index == 2) {
                    current_submenu_index = 2;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    KarmaAttack::karmaSetup();
                    while (wifi_submenu_page == 1 && current_submenu_index == 2 && !feature_exit_requested) {
                        current_submenu_index = 2;
                        in_sub_menu = true;
                        KarmaAttack::karmaLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    KarmaAttack::exit(); // Mark 1.31 unconditional exit (was: never called)
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                }
                break;
            }
        }
    }
}

void handleBluetoothSubmenuButtons() {
    if (isButtonPressed(BTN_UP)) {
        soundPlay(SoundFx::Move); // Mark 1.31
        current_submenu_index = (current_submenu_index - 1 + active_submenu_size) % active_submenu_size;
        last_interaction_time = millis();
        displaySubmenu();
        delay(50) /* Mark 1.28 was 200: enter/exit lag */;
    }

    if (isButtonPressed(BTN_DOWN)) {
        soundPlay(SoundFx::Move); // Mark 1.31
        current_submenu_index = (current_submenu_index + 1) % active_submenu_size;
        last_interaction_time = millis();
        displaySubmenu();
        delay(50) /* Mark 1.28 was 200: enter/exit lag */;
    }

    if (isButtonPressed(BTN_SELECT)) {
        last_interaction_time = millis();
        delay(70);

        if (current_submenu_index == pagedPageBtnIndex()) {
            bluetooth_submenu_page = (bluetooth_submenu_page == 0) ? 1 : 0;
            current_submenu_index = 0;
            applyBluetoothSubmenuPage();
            displaySubmenu();
            delay(50) /* Mark 1.28 was 200: enter/exit lag */;
            return;
        }

        if (current_submenu_index == pagedBackBtnIndex()) {
            in_sub_menu = false;
            feature_active = false;
            feature_exit_requested = false;
            bluetooth_submenu_page = 0;
            waitTouchLift(); displayMenu();
            is_main_menu = false;
            return;
        }

        if (bluetooth_submenu_page == 0 && current_submenu_index == 0) {
            current_submenu_index = 0;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            BleJammer::blejamSetup();
            while (bluetooth_submenu_page == 0 && current_submenu_index == 0 && !feature_exit_requested) {
                current_submenu_index = 0;
                in_sub_menu = true;
                BleJammer::blejamLoop();
                if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            BleJammer::exit();
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }

        if (bluetooth_submenu_page == 0 && current_submenu_index == 1) {
            current_submenu_index = 1;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            BleSpoofer::spooferSetup();
            while (bluetooth_submenu_page == 0 && current_submenu_index == 1 && !feature_exit_requested) {
                current_submenu_index = 1;
                in_sub_menu = true;
                BleSpoofer::spooferLoop();
                if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            BleSpoofer::exit();
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }

        if (bluetooth_submenu_page == 0 && current_submenu_index == 2) {
            current_submenu_index = 2;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            SourApple::sourappleSetup();
            while (bluetooth_submenu_page == 0 && current_submenu_index == 2 && !feature_exit_requested) {
                current_submenu_index = 2;
                in_sub_menu = true;
                SourApple::sourappleLoop();
                if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            SourApple::exit();
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }

        if (bluetooth_submenu_page == 0 && current_submenu_index == 3) {
            current_submenu_index = 3;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            AirTagSpoofer::airTagSetup();
            while (bluetooth_submenu_page == 0 && current_submenu_index == 3 && !feature_exit_requested) {
                current_submenu_index = 3;
                in_sub_menu = true;
                AirTagSpoofer::airTagLoop();
                if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            AirTagSpoofer::exit();
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }

        if (bluetooth_submenu_page == 0 && current_submenu_index == 4) {
            current_submenu_index = 4;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            AirTagSniffer::airTagSnifferSetup();
            while (bluetooth_submenu_page == 0 && current_submenu_index == 4 && !feature_exit_requested) {
                current_submenu_index = 4;
                in_sub_menu = true;
                AirTagSniffer::airTagSnifferLoop();
                if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            AirTagSniffer::exit();
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }

        if (bluetooth_submenu_page == 0 && current_submenu_index == 5) {
            current_submenu_index = 5;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            BleSniffer::blesnifferSetup();
            while (bluetooth_submenu_page == 0 && current_submenu_index == 5 && !feature_exit_requested) {
                current_submenu_index = 5;
                in_sub_menu = true;
                BleSniffer::blesnifferLoop();
                if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            BleSniffer::exit();
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }

        if (bluetooth_submenu_page == 0 && current_submenu_index == 6) {
            current_submenu_index = 6;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            BleScan::bleScanSetup();
            while (bluetooth_submenu_page == 0 && current_submenu_index == 6 && !feature_exit_requested) {
                current_submenu_index = 6;
                in_sub_menu = true;
                BleScan::bleScanLoop();
                if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            BleScan::exit();
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }
        if (bluetooth_submenu_page == 0 && current_submenu_index == 7) {
            runBleDuckyFeature();
        }

        if (bluetooth_submenu_page == 1 && current_submenu_index == 0) {
            current_submenu_index = 0;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            BleSkimmer::bleSkimmerSetup();
            while (bluetooth_submenu_page == 1 && current_submenu_index == 0 && !feature_exit_requested) {
                current_submenu_index = 0;
                in_sub_menu = true;
                BleSkimmer::bleSkimmerLoop();
                if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            BleSkimmer::exit();
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }
    }

    if (!feature_active) {
        int x, y;
        if (!readTouchXY(x, y)) { return; }
        delay(10);

        layoutPagedFooterButtons();
        const int footerHit = FeatureUI::hit(s_pagedFooterBtns, 2, x, y);
        if (footerHit == 0) {
            current_submenu_index = pagedBackBtnIndex();
            last_interaction_time = millis();
            displaySubmenu();
            delay(40) /* Mark 1.28 was 120 */;
            in_sub_menu = false;
            feature_active = false;
            feature_exit_requested = false;
            bluetooth_submenu_page = 0;
            waitTouchLift(); displayMenu();
            is_main_menu = false;
            return;
        }
        if (footerHit == 1) {
            current_submenu_index = pagedPageBtnIndex();
            last_interaction_time = millis();
            displaySubmenu();
            delay(40) /* Mark 1.28 was 120 */;
            bluetooth_submenu_page = (bluetooth_submenu_page == 0) ? 1 : 0;
            current_submenu_index = 0;
            applyBluetoothSubmenuPage();
            displaySubmenu();
            delay(50) /* Mark 1.28 was 200: enter/exit lag */;
            return;
        }

        const int featureCount = bluetoothFeatureCount();
        for (int i = 0; i < featureCount; i++) {
            if (submenuRowHit(i, x, y)) {
                current_submenu_index = i;
                last_interaction_time = millis();
                displaySubmenu();
                delay(50) /* Mark 1.28 was 200: enter/exit lag */;

                if (bluetooth_submenu_page == 0 && current_submenu_index == 0) {
                    current_submenu_index = 0;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    BleJammer::blejamSetup();
                    while (bluetooth_submenu_page == 0 && current_submenu_index == 0 && !feature_exit_requested) {
                        current_submenu_index = 0;
                        in_sub_menu = true;
                        BleJammer::blejamLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    BleJammer::exit();
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (bluetooth_submenu_page == 0 && current_submenu_index == 1) {
                    current_submenu_index = 1;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    BleSpoofer::spooferSetup();
                    while (bluetooth_submenu_page == 0 && current_submenu_index == 1 && !feature_exit_requested) {
                        current_submenu_index = 1;
                        in_sub_menu = true;
                        BleSpoofer::spooferLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    BleSpoofer::exit();
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (bluetooth_submenu_page == 0 && current_submenu_index == 2) {
                    current_submenu_index = 2;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    SourApple::sourappleSetup();
                    while (bluetooth_submenu_page == 0 && current_submenu_index == 2 && !feature_exit_requested) {
                        current_submenu_index = 2;
                        in_sub_menu = true;
                        SourApple::sourappleLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    SourApple::exit();
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (bluetooth_submenu_page == 0 && current_submenu_index == 3) {
                    current_submenu_index = 3;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    AirTagSpoofer::airTagSetup();
                    while (bluetooth_submenu_page == 0 && current_submenu_index == 3 && !feature_exit_requested) {
                        current_submenu_index = 3;
                        in_sub_menu = true;
                        AirTagSpoofer::airTagLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    AirTagSpoofer::exit();
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (bluetooth_submenu_page == 0 && current_submenu_index == 4) {
                    current_submenu_index = 4;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    AirTagSniffer::airTagSnifferSetup();
                    while (bluetooth_submenu_page == 0 && current_submenu_index == 4 && !feature_exit_requested) {
                        current_submenu_index = 4;
                        in_sub_menu = true;
                        AirTagSniffer::airTagSnifferLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    AirTagSniffer::exit();
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (bluetooth_submenu_page == 0 && current_submenu_index == 5) {
                    current_submenu_index = 5;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    BleSniffer::blesnifferSetup();
                    while (bluetooth_submenu_page == 0 && current_submenu_index == 5 && !feature_exit_requested) {
                        current_submenu_index = 5;
                        in_sub_menu = true;
                        BleSniffer::blesnifferLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    BleSniffer::exit();
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (bluetooth_submenu_page == 0 && current_submenu_index == 6) {
                    current_submenu_index = 6;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    BleScan::bleScanSetup();
                    while (bluetooth_submenu_page == 0 && current_submenu_index == 6 && !feature_exit_requested) {
                        current_submenu_index = 6;
                        in_sub_menu = true;
                        BleScan::bleScanLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    BleScan::exit();
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (bluetooth_submenu_page == 0 && current_submenu_index == 7) {
                    runBleDuckyFeature();
                } else if (bluetooth_submenu_page == 1 && current_submenu_index == 0) {
                    current_submenu_index = 0;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    BleSkimmer::bleSkimmerSetup();
                    while (bluetooth_submenu_page == 1 && current_submenu_index == 0 && !feature_exit_requested) {
                        current_submenu_index = 0;
                        in_sub_menu = true;
                        BleSkimmer::bleSkimmerLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    BleSkimmer::exit();
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                }
                break;
            }
        }
    }
}

void handleNRFSubmenuButtons() {
    if (isButtonPressed(BTN_UP)) {
        soundPlay(SoundFx::Move); // Mark 1.31
        current_submenu_index = (current_submenu_index - 1 + active_submenu_size) % active_submenu_size;
        if (current_submenu_index < 0) {
            current_submenu_index = NUM_SUBMENU_ITEMS - 1;
        }
        last_interaction_time = millis();
        displaySubmenu();
        delay(50) /* Mark 1.28 was 200: enter/exit lag */;
    }

    if (isButtonPressed(BTN_DOWN)) {
        soundPlay(SoundFx::Move); // Mark 1.31
        current_submenu_index = (current_submenu_index + 1) % active_submenu_size;
        if (current_submenu_index >= NUM_SUBMENU_ITEMS) {
            current_submenu_index = 0;
        }
        last_interaction_time = millis();
        displaySubmenu();
        delay(50) /* Mark 1.28 was 200: enter/exit lag */;
    }

    if (isButtonPressed(BTN_SELECT)) {
        last_interaction_time = millis();
        delay(50) /* Mark 1.28 was 200: enter/exit lag */;

        if (current_submenu_index == 6) {
            in_sub_menu = false;
            feature_active = false;
            feature_exit_requested = false;
            waitTouchLift(); displayMenu();
            is_main_menu = false;
        }

        if (current_submenu_index == 0) {
            current_submenu_index = 0;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            Scanner::scannerSetup();
            while (current_submenu_index == 0 && !feature_exit_requested) {
                current_submenu_index = 0;
                in_sub_menu = true;
                Scanner::scannerLoop();
                if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            Scanner::exit();
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }

        if (current_submenu_index == 1) {
            current_submenu_index = 1;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            ProtoKill::prokillSetup();
            while (current_submenu_index == 1 && !feature_exit_requested) {
                current_submenu_index = 1;
                in_sub_menu = true;
                ProtoKill::prokillLoop();
                if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            ProtoKill::exit();
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }

        if (current_submenu_index == 2) {
            current_submenu_index = 2;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            EsbSniffer::esbSnifferSetup();
            while (current_submenu_index == 2 && !feature_exit_requested) {
                current_submenu_index = 2;
                in_sub_menu = true;
                EsbSniffer::esbSnifferLoop();
                if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            EsbSniffer::exit();
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }

        if (current_submenu_index == 3) {
            current_submenu_index = 3;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            EsbReplay::esbReplaySetup();
            while (current_submenu_index == 3 && !feature_exit_requested) {
                current_submenu_index = 3;
                in_sub_menu = true;
                EsbReplay::esbReplayLoop();
                if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            EsbReplay::exit();
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }

        if (current_submenu_index == 4) {
            current_submenu_index = 4;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            MouseJack::mouseJackSetup();
            while (current_submenu_index == 4 && !feature_exit_requested) {
                current_submenu_index = 4;
                in_sub_menu = true;
                MouseJack::mouseJackLoop();
                if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            MouseJack::exit();
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }

        if (current_submenu_index == 5) {
            current_submenu_index = 5;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            MouseJackInject::mouseJackInjectSetup();
            while (current_submenu_index == 5 && !feature_exit_requested) {
                current_submenu_index = 5;
                in_sub_menu = true;
                MouseJackInject::mouseJackInjectLoop();
                if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            MouseJackInject::exit();
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }
    }

    if (!feature_active) {
        int x, y;
        if (!readTouchXY(x, y)) { return; }
        delay(10);
        for (int i = 0; i < active_submenu_size; i++) {
            if (submenuRowHit(i, x, y)) {
                current_submenu_index = i;
                last_interaction_time = millis();
                displaySubmenu();
                delay(50) /* Mark 1.28 was 200: enter/exit lag */;

                if (current_submenu_index == 6) {
                    in_sub_menu = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); displayMenu();
                    is_main_menu = false;
                } else if (current_submenu_index == 0) {
                    current_submenu_index = 0;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    Scanner::scannerSetup();
                    while (current_submenu_index == 0 && !feature_exit_requested) {
                        current_submenu_index = 0;
                        in_sub_menu = true;
                        Scanner::scannerLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    Scanner::exit();
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (current_submenu_index == 1) {
                    current_submenu_index = 1;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    ProtoKill::prokillSetup();
                    while (current_submenu_index == 1 && !feature_exit_requested) {
                        current_submenu_index = 1;
                        in_sub_menu = true;
                        ProtoKill::prokillLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    ProtoKill::exit();
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (current_submenu_index == 2) {
                    current_submenu_index = 2;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    EsbSniffer::esbSnifferSetup();
                    while (current_submenu_index == 2 && !feature_exit_requested) {
                        current_submenu_index = 2;
                        in_sub_menu = true;
                        EsbSniffer::esbSnifferLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    EsbSniffer::exit();
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (current_submenu_index == 3) {
                    current_submenu_index = 3;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    EsbReplay::esbReplaySetup();
                    while (current_submenu_index == 3 && !feature_exit_requested) {
                        current_submenu_index = 3;
                        in_sub_menu = true;
                        EsbReplay::esbReplayLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    EsbReplay::exit();
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (current_submenu_index == 4) {
                    current_submenu_index = 4;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    MouseJack::mouseJackSetup();
                    while (current_submenu_index == 4 && !feature_exit_requested) {
                        current_submenu_index = 4;
                        in_sub_menu = true;
                        MouseJack::mouseJackLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    MouseJack::exit();
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (current_submenu_index == 5) {
                    current_submenu_index = 5;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    MouseJackInject::mouseJackInjectSetup();
                    while (current_submenu_index == 5 && !feature_exit_requested) {
                        current_submenu_index = 5;
                        in_sub_menu = true;
                        MouseJackInject::mouseJackInjectLoop();
                        if (isButtonPressed(BTN_SELECT) || featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    MouseJackInject::exit();
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                }
                break;
            }
        }
    }
}

void handleSubGHzSubmenuButtons() {
    if (isButtonPressed(BTN_UP)) {
        soundPlay(SoundFx::Move); // Mark 1.31
        current_submenu_index = (current_submenu_index - 1 + active_submenu_size) % active_submenu_size;
        if (current_submenu_index < 0) {
            current_submenu_index = NUM_SUBMENU_ITEMS - 1;
        }
        last_interaction_time = millis();
        displaySubmenu();
        delay(50) /* Mark 1.28 was 200: enter/exit lag */;
    }

    if (isButtonPressed(BTN_DOWN)) {
        soundPlay(SoundFx::Move); // Mark 1.31
        current_submenu_index = (current_submenu_index + 1) % active_submenu_size;
        if (current_submenu_index >= NUM_SUBMENU_ITEMS) {
            current_submenu_index = 0;
        }
        last_interaction_time = millis();
        displaySubmenu();
        delay(50) /* Mark 1.28 was 200: enter/exit lag */;
    }

    if (isButtonPressed(BTN_SELECT)) {
        last_interaction_time = millis();
        delay(50) /* Mark 1.28 was 200: enter/exit lag */;

        if (current_submenu_index == 5) {
            in_sub_menu = false;
            feature_active = false;
            feature_exit_requested = false;
            waitTouchLift(); displayMenu();
            is_main_menu = false;
        }

        if (current_submenu_index == 0) {
            current_submenu_index = 0;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            waitTouchLift(); // Mark 1.22 entry anti-leak
            replayat::ReplayAttackSetup();
            while (current_submenu_index == 0 && !feature_exit_requested) {
                current_submenu_index = 0;
                in_sub_menu = true;
                replayat::ReplayAttackLoop();
                if (featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            replayat::ReplayAttackExit(); // Mark 1.22 exit cleanup
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }

        if (current_submenu_index == 1) {
            current_submenu_index = 1;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            waitTouchLift(); // Mark 1.22 entry anti-leak
            subjammer::subjammerSetup();
            while (current_submenu_index == 1 && !feature_exit_requested) {
                current_submenu_index = 1;
                in_sub_menu = true;
                subjammer::subjammerLoop();
                if (featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            subjammer::subjammerExit(); // Mark 1.22 exit cleanup
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }

        if (current_submenu_index == 2) {
            current_submenu_index = 2;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            waitTouchLift(); // Mark 1.22 entry anti-leak
            SubBrute::subBruteSetup();
            while (current_submenu_index == 2 && !feature_exit_requested) {
                current_submenu_index = 2;
                in_sub_menu = true;
                SubBrute::subBruteLoop();
                if (featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            SubBrute::subBruteExit(); // Mark 1.31
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }

        if (current_submenu_index == 3) {
            current_submenu_index = 3;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            waitTouchLift(); // Mark 1.22 entry anti-leak
            jammingdetector::Setup();
            while (current_submenu_index == 3 && !feature_exit_requested) {
                current_submenu_index = 3;
                in_sub_menu = true;
                jammingdetector::Loop();
                if (featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            jammingdetector::Exit(); // Mark 1.31
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }

        if (current_submenu_index == 4) {
            current_submenu_index = 4;
            in_sub_menu = true;
            feature_active = true;
            feature_exit_requested = false;
            waitTouchLift(); // Mark 1.22 entry anti-leak
            SavedProfile::saveSetup();
            while (current_submenu_index == 4 && !feature_exit_requested) {
                current_submenu_index = 4;
                in_sub_menu = true;
                SavedProfile::saveLoop();
                if (featureExitButtonPressed()) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22: bounded, before redraw
                    displaySubmenu();
                    break;
                }
            }
            SavedProfile::saveExit(); // Mark 1.22 exit cleanup
            if (feature_exit_requested) {
                in_sub_menu = true;
                is_main_menu = false;
                submenu_initialized = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22
                displaySubmenu();
            }
        }
    }

    if (!feature_active) {
        int x, y;
        if (!readTouchXY(x, y)) { return; }
        delay(10);
        for (int i = 0; i < active_submenu_size; i++) {
            if (submenuRowHit(i, x, y)) {
                current_submenu_index = i;
                last_interaction_time = millis();
                displaySubmenu();
                delay(50) /* Mark 1.28 was 200: enter/exit lag */;

                if (current_submenu_index == 5) {
                    in_sub_menu = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); displayMenu();
                    is_main_menu = false;
                } else if (current_submenu_index == 0) {
                    current_submenu_index = 0;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22 entry anti-leak
                    replayat::ReplayAttackSetup();
                    while (current_submenu_index == 0 && !feature_exit_requested) {
                        current_submenu_index = 0;
                        in_sub_menu = true;
                        replayat::ReplayAttackLoop();
                        if (featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    replayat::ReplayAttackExit(); // Mark 1.22 exit cleanup
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (current_submenu_index == 1) {
                    current_submenu_index = 1;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22 entry anti-leak
                    subjammer::subjammerSetup();
                    while (current_submenu_index == 1 && !feature_exit_requested) {
                        current_submenu_index = 1;
                        in_sub_menu = true;
                        subjammer::subjammerLoop();
                        if (featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    subjammer::subjammerExit(); // Mark 1.22 exit cleanup
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (current_submenu_index == 2) {
                    current_submenu_index = 2;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22 entry anti-leak
                    SubBrute::subBruteSetup();
                    while (current_submenu_index == 2 && !feature_exit_requested) {
                        current_submenu_index = 2;
                        in_sub_menu = true;
                        SubBrute::subBruteLoop();
                        if (featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    SubBrute::subBruteExit(); // Mark 1.31
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (current_submenu_index == 3) {
                    current_submenu_index = 3;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22 entry anti-leak
                    jammingdetector::Setup();
                    while (current_submenu_index == 3 && !feature_exit_requested) {
                        current_submenu_index = 3;
                        in_sub_menu = true;
                        jammingdetector::Loop();
                        if (featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    jammingdetector::Exit(); // Mark 1.31
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                } else if (current_submenu_index == 4) {
                    current_submenu_index = 4;
                    in_sub_menu = true;
                    feature_active = true;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22 entry anti-leak
                    SavedProfile::saveSetup();
                    while (current_submenu_index == 4 && !feature_exit_requested) {
                        current_submenu_index = 4;
                        in_sub_menu = true;
                        SavedProfile::saveLoop();
                        if (featureExitButtonPressed()) {
                            in_sub_menu = true;
                            is_main_menu = false;
                            submenu_initialized = false;
                            feature_active = false;
                            feature_exit_requested = false;
                            waitTouchLift(); // Mark 1.22: bounded, before redraw
                            displaySubmenu();
                            break;
                        }
                    }
                    SavedProfile::saveExit(); // Mark 1.22 exit cleanup
                    if (feature_exit_requested) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22
                        displaySubmenu();
                    }
                }
                break;
            }
        }
    }
}

constexpr int TOOLS_IDX_TERMINAL = 0;
constexpr int TOOLS_IDX_UPDATE   = 1;
constexpr int TOOLS_IDX_TOUCH    = 2;
constexpr int TOOLS_IDX_TOUCH_TEST = 3;
constexpr int TOOLS_IDX_SD_FILES = 4;
constexpr int TOOLS_IDX_SETTINGS = -1;
constexpr int TOOLS_IDX_SYSMON   = 5;
constexpr int TOOLS_IDX_BACK     = 6;

static void runToolsFeatureExitCleanup() {
    in_sub_menu = true;
    is_main_menu = false;
    submenu_initialized = false;
    feature_active = false;
    feature_exit_requested = false;
    setTouchButtonInputEnabled(false);
    setTouchNavLabels(nullptr, nullptr, nullptr, nullptr, nullptr);
    resetTouchNavHeldState();
    waitTouchLift(); // Mark 1.22: bounded, before redraw
    displaySubmenu();
}

static void runToolsFeature(int idx, void (*setupFn)(), void (*loopFn)()) {
    const bool useTouchNav = (idx != TOOLS_IDX_TOUCH && idx != TOOLS_IDX_TOUCH_TEST);
    current_submenu_index = idx;
    in_sub_menu = true;
    feature_active = true;
    feature_exit_requested = false;
    if (useTouchNav) {
        setTouchButtonInputEnabled(true);
    }
    setupFn();
    while (current_submenu_index == idx && !feature_exit_requested) {
        current_submenu_index = idx;
        in_sub_menu = true;
        loopFn();
        if (feature_exit_requested) {
            break;
        }
        if (!useTouchNav && isButtonPressed(BTN_SELECT)) {
            break;
        }
    }
    if (idx == TOOLS_IDX_TERMINAL) Terminal::terminalExit(); // Mark 1.30
    // Reaudit 31: FirmwareUpdate teardown ONCE, here, before the
    // cleanup redraw (was: inside updateLoop AND after cleanup).
    if (idx == TOOLS_IDX_UPDATE) FirmwareUpdate::exit();
    runToolsFeatureExitCleanup();
}

static void launchToolsFeature(int idx) {
    switch (idx) {
        case TOOLS_IDX_TERMINAL:
            runToolsFeature(idx, Terminal::terminalSetup, Terminal::terminalLoop);
            break;
        case TOOLS_IDX_UPDATE:
            runToolsFeature(idx, FirmwareUpdate::updateSetup, FirmwareUpdate::updateLoop);
            break;
        case TOOLS_IDX_TOUCH:
            runToolsFeature(idx, TouchCalib::setup, TouchCalib::loop);
            break;
        case TOOLS_IDX_TOUCH_TEST:
            runToolsFeature(idx, TouchTest::setup, TouchTest::loop);
            break;
        case TOOLS_IDX_SD_FILES:
            runToolsFeature(idx, SdFileManager::setup, SdFileManager::loop);
            break;
        case TOOLS_IDX_SYSMON:
            runToolsFeature(idx, SystemMonitor::setup, SystemMonitor::loop);
            break;
        default:
            break;
    }
}

void handleToolsSubmenuButtons() {
    if (isButtonPressed(BTN_UP)) {
        soundPlay(SoundFx::Move); // Mark 1.31
        current_submenu_index = (current_submenu_index - 1 + active_submenu_size) % active_submenu_size;
        last_interaction_time = millis();
        displaySubmenu();
        delay(50) /* Mark 1.28 was 200: enter/exit lag */;
    }

    if (isButtonPressed(BTN_DOWN)) {
        soundPlay(SoundFx::Move); // Mark 1.31
        current_submenu_index = (current_submenu_index + 1) % active_submenu_size;
        last_interaction_time = millis();
        displaySubmenu();
        delay(50) /* Mark 1.28 was 200: enter/exit lag */;
    }

    if (isButtonPressed(BTN_SELECT)) {
        last_interaction_time = millis();
        delay(50) /* Mark 1.28 was 200: enter/exit lag */;

        if (current_submenu_index == TOOLS_IDX_BACK) {
            in_sub_menu = false;
            feature_active = false;
            feature_exit_requested = false;
            waitTouchLift(); displayMenu();
            is_main_menu = false;
            return;
        }

        launchToolsFeature(current_submenu_index);
        return;
    }

    if (!feature_active) {
        int x, y;
        if (!readTouchXY(x, y)) {
            return;
        }

        for (int i = 0; i < active_submenu_size; i++) {
            if (submenuRowHit(i, x, y)) {
                current_submenu_index = i;
                last_interaction_time = millis();
                displaySubmenu();
                delay(50) /* Mark 1.28 was 200: enter/exit lag */;

                if (current_submenu_index == TOOLS_IDX_BACK) {
                    in_sub_menu = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); displayMenu();
                    is_main_menu = false;
                } else {
                    launchToolsFeature(current_submenu_index);
                }
                break;
            }
        }
    }
}

static void otherDismissPlaceholder() {
    delay(25);
    while (isButtonPressed(BTN_SELECT) || isButtonPressed(BTN_LEFT)) {
        delay(5);
    }
    while (!isButtonPressed(BTN_SELECT) && !isButtonPressed(BTN_LEFT)) {
        int x = 0, y = 0;
        if (!readTouchXYDismiss(x, y) && !readTouchXY(x, y)) {
            delay(12);
            continue;
        }
        if (isNotificationVisible()) {
            NotificationAction a = notificationHandleTouch(x, y);
            if (a != NotificationAction::None) {
                break;
            }
            hideNotification();
        }
        break;
    }
    if (in_sub_menu) {
        submenu_initialized = false;
        if (current_menu_index == 2 && other_layer == OTHER_LAYER_HOME) {
            other_menu_grid_initialized = false;
            last_other_menu_index = -1;
        }
        displaySubmenu();
    }
}

static void otherRfidReturnGuard() {
    delay(40) /* Mark 1.28 was 120 */;
    for (int i = 0; i < 120; i++) {
        if (!isButtonPressed(BTN_SELECT) && !isButtonPressed(BTN_LEFT) &&
            !isButtonPressed(BTN_RIGHT) && !isButtonPressed(BTN_UP) &&
            !isButtonPressed(BTN_DOWN) && !isTouchDownDismiss()) {
            break;
        }
        delay(5);
    }
    delay(40) /* Mark 1.28 was 120 */;
}

static void otherRfidPlaceholderAction(int idx) {
    feature_active = true;
    // Mark 1.31: draw probing text BEFORE pausing background tasks
    // (pause can take seconds; screen looked frozen on entry).
    tft.fillScreen(FEATURE_BG); tft.setTextFont(1); tft.setTextSize(1); tft.setTextColor(UI_ICON, FEATURE_BG);
    tft.setCursor(10, 140); tft.print("Probing PN532 (SDA9/SCL8)...");
    pauseBackgroundRadioTasks();
    for (;;) { // in-place Retry/Back, no menu bounce
        if (RfidNfc::begin()) break;
        if (RfidNfc::probeCancelled()) { feature_active = false; return; }
        showNotificationActions("RFID/NFC",
            "PN532 not found. Set HAT Switch 2 = PN532, then retry.\nOK = Retry, X = Back", false);
        bool retry = false;
        for (;;) {
            int x = 0, y = 0;
            if (readTouchXY(x, y)) {
                NotificationAction a = notificationHandleTouch(x, y);
                if (a == NotificationAction::Ok) { retry = true; break; }
                if (a == NotificationAction::Close) break;
            }
            if (isButtonPressed(BTN_SELECT)) { hideNotification(); retry = true; break; }
            if (isButtonPressed(BTN_LEFT)) { hideNotification(); break; }
            delay(10);
        }
        if (!retry) { feature_active = false; return; }
        tft.fillScreen(FEATURE_BG); tft.setTextFont(1); tft.setTextSize(1);
        tft.setTextColor(UI_ICON, FEATURE_BG);
        tft.setCursor(10, 140); tft.print("Probing PN532 (SDA9/SCL8)...");
    }
    feature_exit_requested = false;
    setTouchButtonInputEnabled(true);
    for (;;) {
        RfidNfc::clearSessionRetry();
        switch (idx) {
            case 0:
                RfidNfc::sessionCardReader();
                break;
            case 1:
                RfidNfc::sessionClone();
                break;
            case 2:
                RfidNfc::sessionErase();
                break;
            case 3:
                RfidNfc::sessionDump();
                break;
            case 4:
                RfidNfc::sessionDecodeAccess();
                break;
            case 5:
                RfidNfc::sessionJamReader();
                break;
            case 6:
                RfidNfc::sessionTagDisrupt();
                break;
            case 7:
                RfidNfc::sessionDisruptEmulate();
                break;
            default:
                feature_active = false;
                restoreSdAfterSharedSpi();
                return;
        }
        if (feature_exit_requested || !RfidNfc::consumeSessionRetry()) {
            break;
        }
        feature_exit_requested = false;
    }
    // Mark 1.25: no SD remount after I2C RFID (cancel freeze)
    otherRfidReturnGuard();
    submenu_initialized = false;
    displaySubmenu();
    feature_active = false;
}

static void otherGpsPlaceholderAction(int idx) {
    feature_active = true;
    if (idx == 0) {
        feature_exit_requested = false;
        setTouchButtonInputEnabled(true);
        for (;;) {
            GpsWardriver::clearSessionRetry();
            GpsWardriver::session();
            if (feature_exit_requested || !GpsWardriver::consumeSessionRetry()) {
                break;
            }
            feature_exit_requested = false;
        }
        setTouchButtonInputEnabled(false);
    } else {
        switch (idx) {
            case 1:
                GpsSatelliteScanner::session();
                break;
            default:
                feature_active = false;
                return;
        }
    }
    otherRfidReturnGuard();
    submenu_initialized = false;
    displaySubmenu();
    feature_active = false;
}

void handleOtherSubmenuButtons() {
    if (other_layer == OTHER_LAYER_HOME) {
        const int og_rows =
            (other_NUM_SUBMENU_ITEMS + OTHER_GRID_COLS - 1) / OTHER_GRID_COLS;

        if (isButtonPressed(BTN_UP)) {
            int row = current_submenu_index / OTHER_GRID_COLS;
            if (row > 0) {
                current_submenu_index -= OTHER_GRID_COLS;
            } else {
                current_submenu_index += OTHER_GRID_COLS * (og_rows - 1);
            }
            last_interaction_time = millis();
            displaySubmenu();
            delay(50) /* Mark 1.28 was 200: enter/exit lag */;
        }

        if (isButtonPressed(BTN_DOWN)) {
            int row = current_submenu_index / OTHER_GRID_COLS;
            if (row < og_rows - 1) {
                current_submenu_index += OTHER_GRID_COLS;
            } else {
                current_submenu_index -= OTHER_GRID_COLS * (og_rows - 1);
            }
            last_interaction_time = millis();
            displaySubmenu();
            delay(50) /* Mark 1.28 was 200: enter/exit lag */;
        }

        if (isButtonPressed(BTN_LEFT)) {
            int col = current_submenu_index % OTHER_GRID_COLS;
            if (col > 0) {
                current_submenu_index--;
            } else {
                current_submenu_index++;
            }
            last_interaction_time = millis();
            displaySubmenu();
            delay(50) /* Mark 1.28 was 200: enter/exit lag */;
        }

        if (isButtonPressed(BTN_RIGHT)) {
            int col = current_submenu_index % OTHER_GRID_COLS;
            if (col < OTHER_GRID_COLS - 1) {
                current_submenu_index++;
            } else {
                current_submenu_index--;
            }
            last_interaction_time = millis();
            displaySubmenu();
            delay(50) /* Mark 1.28 was 200: enter/exit lag */;
        }
    } else {
        if (isButtonPressed(BTN_UP)) {
            current_submenu_index =
                (current_submenu_index - 1 + active_submenu_size) % active_submenu_size;
            last_interaction_time = millis();
            displaySubmenu();
            delay(50) /* Mark 1.28 was 200: enter/exit lag */;
        }

        if (isButtonPressed(BTN_DOWN)) {
            current_submenu_index = (current_submenu_index + 1) % active_submenu_size;
            last_interaction_time = millis();
            displaySubmenu();
            delay(50) /* Mark 1.28 was 200: enter/exit lag */;
        }
    }

    if (isButtonPressed(BTN_SELECT)) {
        last_interaction_time = millis();
        delay(50) /* Mark 1.28 was 200: enter/exit lag */;

        if (other_layer == OTHER_LAYER_HOME) {
            if (current_submenu_index == other_NUM_SUBMENU_ITEMS - 1) {
                in_sub_menu = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); displayMenu();
                is_main_menu = false;
            } else if (current_submenu_index == 0) {
                other_layer = OTHER_LAYER_IR;
                other_menu_grid_initialized = false;
                last_other_menu_index = -1;
                current_submenu_index = 0;
                updateActiveSubmenu();
                submenu_initialized = false;
                displaySubmenu();
            } else if (current_submenu_index == 1) {
                other_layer = OTHER_LAYER_RFID;
                other_menu_grid_initialized = false;
                last_other_menu_index = -1;
                current_submenu_index = 0;
                updateActiveSubmenu();
                submenu_initialized = false;
                displaySubmenu();
            } else if (current_submenu_index == 2) {
                other_layer = OTHER_LAYER_GPS;
                other_menu_grid_initialized = false;
                last_other_menu_index = -1;
                current_submenu_index = 0;
                updateActiveSubmenu();
                submenu_initialized = false;
                displaySubmenu();
            }
        } else if (other_layer == OTHER_LAYER_IR) {
            if (current_submenu_index == ir_NUM_SUBMENU_ITEMS - 1) { in_sub_menu=false; feature_active=false; feature_exit_requested=false; menu_initialized=false; displayMenu(); is_main_menu=false;
            } else if (current_submenu_index == 0) {
                current_submenu_index = 0;
                in_sub_menu = true;
                feature_active = true;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22 entry anti-leak
                IRRemoteFeature::setup();
                while (current_submenu_index == 0 && !feature_exit_requested) {
                    current_submenu_index = 0;
                    in_sub_menu = true;
                    IRRemoteFeature::loop();
                    if (featureExitButtonPressed()) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22: bounded, before redraw
                        displaySubmenu();
                        break;
                    }
                }
                IRRemoteFeature::exit(); // Mark 1.22 exit cleanup
                if (feature_exit_requested) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22
                    displaySubmenu();
                }
            } else if (current_submenu_index == 1) {
                current_submenu_index = 1;
                in_sub_menu = true;
                feature_active = true;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22 entry anti-leak
                IRSavedProfile::setup();
                while (current_submenu_index == 1 && !feature_exit_requested) {
                    current_submenu_index = 1;
                    in_sub_menu = true;
                    IRSavedProfile::loop();
                    if (featureExitButtonPressed()) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22: bounded, before redraw
                        displaySubmenu();
                        break;
                    }
                }
                IRSavedProfile::exit(); // Mark 1.22 exit cleanup
                if (feature_exit_requested) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22
                    displaySubmenu();
                }
            } else if (current_submenu_index == 2) {
                current_submenu_index = 2;
                in_sub_menu = true;
                feature_active = true;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22 entry anti-leak
                IRUniversalController::setup();
                while (current_submenu_index == 2 && !feature_exit_requested) {
                    current_submenu_index = 2;
                    in_sub_menu = true;
                    IRUniversalController::loop();
                    if (featureExitButtonPressed()) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22: bounded, before redraw
                        displaySubmenu();
                        break;
                    }
                }
                IRUniversalController::exit(); // Mark 1.22 exit cleanup
                if (feature_exit_requested) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22
                    displaySubmenu();
                }
            } else if (current_submenu_index == 3) {
                current_submenu_index = 3;
                in_sub_menu = true;
                feature_active = true;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22 entry anti-leak
                IRMortalTvBgone::setup();
                while (current_submenu_index == 3 && !feature_exit_requested) {
                    current_submenu_index = 3;
                    in_sub_menu = true;
                    IRMortalTvBgone::loop();
                    if (featureExitButtonPressed()) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22: bounded, before redraw
                        displaySubmenu();
                        break;
                    }
                }
                IRMortalTvBgone::exit(); // Mark 1.22 exit cleanup
                if (feature_exit_requested) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22
                    displaySubmenu();
                }
            }
        } else if (other_layer == OTHER_LAYER_RFID) {
            if (current_submenu_index == rfid_NUM_SUBMENU_ITEMS - 1) { in_sub_menu=false; feature_active=false; feature_exit_requested=false; menu_initialized=false; displayMenu(); is_main_menu=false;
            } else {
                otherRfidPlaceholderAction(current_submenu_index);
            }
        } else if (other_layer == OTHER_LAYER_GPS) {
            if (current_submenu_index == gps_NUM_SUBMENU_ITEMS - 1) { in_sub_menu=false; feature_active=false; feature_exit_requested=false; menu_initialized=false; displayMenu(); is_main_menu=false;
            } else {
                otherGpsPlaceholderAction(current_submenu_index);
            }
        }
    }

    if (!feature_active) {
        int x, y;
        if (!readTouchXY(x, y)) { return; }
        delay(10);

        int touched_slot = -1;
        if (other_layer == OTHER_LAYER_HOME) {
            for (int i = 0; i < other_NUM_SUBMENU_ITEMS; i++) {
                int column = i % OTHER_GRID_COLS;
                int row = i / OTHER_GRID_COLS;
                int x_position = (column == 0) ? X_OFFSET_LEFT : X_OFFSET_RIGHT;
                int y_position = Y_START + row * Y_SPACING;
                int button_x1 = x_position;
                int button_y1 = y_position;
                int button_x2 = x_position + 100;
                int button_y2 = y_position + 60;
                if (x >= button_x1 && x <= button_x2 && y >= button_y1 && y <= button_y2) {
                    touched_slot = i;
                    break;
                }
            }
        } else {
            for (int i = 0; i < active_submenu_size; i++) {
                if (submenuRowHit(i, x, y)) {
                    touched_slot = i;
                    break;
                }
            }
        }

        if (touched_slot < 0) {
            return;
        }

        current_submenu_index = touched_slot;
        last_interaction_time = millis();
        displaySubmenu();
        delay(50) /* Mark 1.28 was 200: enter/exit lag */;

        if (other_layer == OTHER_LAYER_HOME) {
            if (current_submenu_index == other_NUM_SUBMENU_ITEMS - 1) {
                in_sub_menu = false;
                feature_active = false;
                feature_exit_requested = false;
                waitTouchLift(); displayMenu();
                is_main_menu = false;
            } else if (current_submenu_index == 0) {
                other_layer = OTHER_LAYER_IR;
                other_menu_grid_initialized = false;
                last_other_menu_index = -1;
                current_submenu_index = 0;
                updateActiveSubmenu();
                submenu_initialized = false;
                displaySubmenu();
            } else if (current_submenu_index == 1) {
                other_layer = OTHER_LAYER_RFID;
                other_menu_grid_initialized = false;
                last_other_menu_index = -1;
                current_submenu_index = 0;
                updateActiveSubmenu();
                submenu_initialized = false;
                displaySubmenu();
            } else if (current_submenu_index == 2) {
                other_layer = OTHER_LAYER_GPS;
                other_menu_grid_initialized = false;
                last_other_menu_index = -1;
                current_submenu_index = 0;
                updateActiveSubmenu();
                submenu_initialized = false;
                displaySubmenu();
            }
        } else if (other_layer == OTHER_LAYER_IR) {
            if (current_submenu_index == ir_NUM_SUBMENU_ITEMS - 1) { in_sub_menu=false; feature_active=false; feature_exit_requested=false; menu_initialized=false; displayMenu(); is_main_menu=false;
            } else if (current_submenu_index == 0) {
                current_submenu_index = 0;
                in_sub_menu = true;
                feature_active = true;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22 entry anti-leak
                IRRemoteFeature::setup();
                while (current_submenu_index == 0 && !feature_exit_requested) {
                    current_submenu_index = 0;
                    in_sub_menu = true;
                    IRRemoteFeature::loop();
                    if (featureExitButtonPressed()) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22: bounded, before redraw
                        displaySubmenu();
                        break;
                    }
                }
                IRRemoteFeature::exit(); // Mark 1.22 exit cleanup
                if (feature_exit_requested) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22
                    displaySubmenu();
                }
            } else if (current_submenu_index == 1) {
                current_submenu_index = 1;
                in_sub_menu = true;
                feature_active = true;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22 entry anti-leak
                IRSavedProfile::setup();
                while (current_submenu_index == 1 && !feature_exit_requested) {
                    current_submenu_index = 1;
                    in_sub_menu = true;
                    IRSavedProfile::loop();
                    if (featureExitButtonPressed()) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22: bounded, before redraw
                        displaySubmenu();
                        break;
                    }
                }
                IRSavedProfile::exit(); // Mark 1.22 exit cleanup
                if (feature_exit_requested) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22
                    displaySubmenu();
                }
            } else if (current_submenu_index == 2) {
                current_submenu_index = 2;
                in_sub_menu = true;
                feature_active = true;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22 entry anti-leak
                IRUniversalController::setup();
                while (current_submenu_index == 2 && !feature_exit_requested) {
                    current_submenu_index = 2;
                    in_sub_menu = true;
                    IRUniversalController::loop();
                    if (featureExitButtonPressed()) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22: bounded, before redraw
                        displaySubmenu();
                        break;
                    }
                }
                IRUniversalController::exit(); // Mark 1.22 exit cleanup
                if (feature_exit_requested) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22
                    displaySubmenu();
                }
            } else if (current_submenu_index == 3) {
                current_submenu_index = 3;
                in_sub_menu = true;
                feature_active = true;
                feature_exit_requested = false;
                waitTouchLift(); // Mark 1.22 entry anti-leak
                IRMortalTvBgone::setup();
                while (current_submenu_index == 3 && !feature_exit_requested) {
                    current_submenu_index = 3;
                    in_sub_menu = true;
                    IRMortalTvBgone::loop();
                    if (featureExitButtonPressed()) {
                        in_sub_menu = true;
                        is_main_menu = false;
                        submenu_initialized = false;
                        feature_active = false;
                        feature_exit_requested = false;
                        waitTouchLift(); // Mark 1.22: bounded, before redraw
                        displaySubmenu();
                        break;
                    }
                }
                IRMortalTvBgone::exit(); // Mark 1.22 exit cleanup
                if (feature_exit_requested) {
                    in_sub_menu = true;
                    is_main_menu = false;
                    submenu_initialized = false;
                    feature_active = false;
                    feature_exit_requested = false;
                    waitTouchLift(); // Mark 1.22
                    displaySubmenu();
                }
            }
        } else if (other_layer == OTHER_LAYER_RFID) {
            if (current_submenu_index == rfid_NUM_SUBMENU_ITEMS - 1) { in_sub_menu=false; feature_active=false; feature_exit_requested=false; menu_initialized=false; displayMenu(); is_main_menu=false;
            } else {
                otherRfidPlaceholderAction(current_submenu_index);
            }
        } else if (other_layer == OTHER_LAYER_GPS) {
            if (current_submenu_index == gps_NUM_SUBMENU_ITEMS - 1) { in_sub_menu=false; feature_active=false; feature_exit_requested=false; menu_initialized=false; displayMenu(); is_main_menu=false;
            } else {
                otherGpsPlaceholderAction(current_submenu_index);
            }
        }
    }
}

void handleAboutPage() {
  feature_active = true;
  feature_exit_requested = false;

  MortalUI::gridBg();
  currentBatteryVoltage = readBatteryVoltage();
  drawStatusBar(currentBatteryVoltage, true);
  MortalUI::header("ABOUT","MORTAL DIV // MARK 1.0.0");
  MortalUI::panel(8,62,224,218,true);

  tft.setTextDatum(TL_DATUM);
  tft.setTextSize(1);

  tft.setTextFont(2);
  tft.setTextColor(UI_ICON, MortalUI::PANEL);
  tft.setCursor(20, 72);
  tftPrintObf(OBF_PN, sizeof(OBF_PN));

  tft.setTextFont(1);
  tft.setTextColor(UI_DIM_TEXT, MortalUI::PANEL);
  tft.setCursor(20, 92);
  tft.print("Built by ");
  tftPrintObf(OBF_DN, sizeof(OBF_DN));
  tft.print(" - ");
  tft.print(MORTALDIV_VERSION);

  tft.drawFastHLine(20, 110, 200, MortalUI::CYAN);

  const int xLabel = 20;
  const int xValue = 68; // Mark 1.22: About values fit (mail)
  int y = 128;
  const int step = 22;

  tft.setTextColor(UI_DIM_TEXT, MortalUI::PANEL);
  tft.setCursor(xLabel, y);
  tft.print("Board");
  tft.setTextColor(UI_TEXT, MortalUI::PANEL);
  tft.setCursor(xValue, y);
  tft.print(MORTALDIV_BOARD_NAME);
  y += step;

  tft.setTextColor(UI_DIM_TEXT, MortalUI::PANEL);
  tft.setCursor(xLabel, y);
  tft.print("Mail");
  tft.setTextColor(UI_TEXT, MortalUI::PANEL);
  tft.setCursor(xValue, y);
  tftPrintObf(OBF_EM, sizeof(OBF_EM));
  y += step;

  tft.setTextColor(UI_DIM_TEXT, MortalUI::PANEL);
  tft.setCursor(xLabel, y);
  tft.print("GitHub");
  tft.setTextColor(UI_TEXT, MortalUI::PANEL);
  tft.setCursor(xValue, y);
  tftPrintObf(OBF_GH, sizeof(OBF_GH));
  y += step;

  tft.setTextColor(UI_DIM_TEXT, MortalUI::PANEL);
  tft.setCursor(xLabel, y);
  tft.print("Web");
  tft.setTextColor(UI_TEXT, MortalUI::PANEL);
  tft.setCursor(xValue, y);
  tftPrintObf(OBF_WB, sizeof(OBF_WB));

  tft.setTextColor(UI_DIM_TEXT, MortalUI::PANEL);
  tft.setCursor(20, 292);
  tft.print("SELECT / tap to go back");

  while (!feature_exit_requested) {
    powerStableTick(); // reaudit 3: About loop lifts caps/CPU too
    if (isButtonPressed(BTN_SELECT) || isButtonPressed(BTN_LEFT)) {
      soundPlay(SoundFx::Back); // Mark 1.33 About was silent
      last_interaction_time = millis();
      feature_exit_requested = true;
      delay(50) /* Mark 1.28 was 200: enter/exit lag */;
      break;
    }

    int x, ty;
    if (readTouchXY(x, ty)) {
      soundPlay(SoundFx::Back); // Mark 1.33
      last_interaction_time = millis();
      feature_exit_requested = true;
      delay(50) /* Mark 1.28 was 200: enter/exit lag */;
      break;
    }

    delay(20);
  }

  feature_active = false;
  feature_exit_requested = false;
  in_sub_menu = false;
  submenu_initialized = false;

  menu_initialized = false;
  last_menu_index = -1;
  is_main_menu = false;
  waitTouchLift(); displayMenu();
}

void handleSettingsSubmenuButtons() {

  feature_active = true;
  feature_exit_requested = false;

  AppSettingsUI::setup();
  while (!feature_exit_requested) {
    AppSettingsUI::loop();
  }

  feature_active = false;
  feature_exit_requested = false;

  in_sub_menu = false;
  submenu_initialized = false;

  menu_initialized = false;
  last_menu_index = -1;
  is_main_menu = false;
  waitTouchLift(); displayMenu();
}

void handleButtons() {
    // Mark 1.26: select effect on press edge (queued, non-blocking;
    // tone task silences it even if a feature loop takes over).
    {
        static bool s_touchWasDown = false;
        const bool down = isTouchDown();
        if (down && !s_touchWasDown && !feature_active) soundPlay(SoundFx::Select); // Mark 1.31 gate
        s_touchWasDown = down;
    }
    if (in_sub_menu) {
        const bool wasInSubMenu = in_sub_menu;
        switch (current_menu_index) {

            case 0: handleWiFiSubmenuButtons(); break;
            case 1: handleNRFSubmenuButtons(); break;
            case 2: handleOtherSubmenuButtons(); break;
            case 3: /* Settings: full-screen AppSettings, not list submenu */ break;
            case 4: handleBluetoothSubmenuButtons(); break;
            case 5: handleSubGHzSubmenuButtons(); break;
            case 6: handleToolsSubmenuButtons(); break;
            default: break;
        }
        if (wasInSubMenu && !in_sub_menu) soundPlay(SoundFx::Back);
    } else {

        if (isButtonPressed(BTN_UP) || isButtonPressed(BTN_LEFT)) {
            soundPlay(SoundFx::Move); s_mainSel=(s_mainSel+kMainCount-1)%kMainCount;
            last_interaction_time=millis(); displayMenu(); delay(50);
        }
        if (isButtonPressed(BTN_DOWN) || isButtonPressed(BTN_RIGHT)) {
            soundPlay(SoundFx::Move); s_mainSel=(s_mainSel+1)%kMainCount;
            last_interaction_time=millis(); displayMenu(); delay(50);
        }
        if (isButtonPressed(BTN_SELECT)) { enterMainEntry(s_mainSel); return; }
        static unsigned long lastTouchTime=0;
        if (!feature_active && millis()-lastTouchTime>=30) {
            int x,y; if(!readTouchXY(x,y)) return;
            int startY=y; int lastY=y; unsigned long t0=millis();
            while(isTouchDownDismiss() && millis()-t0<1500){ int tx,ty; if(readTouchXY(tx,ty)){lastY=ty;} delay(5); }
            lastTouchTime=millis(); last_interaction_time=millis();
            int dy=lastY-startY;
            if (y>=282 && y<316) { // big PREV/OPEN/NEXT buttons
                if (x>=8 && x<76) { soundPlay(SoundFx::Move); s_mainSel=(s_mainSel+kMainCount-1)%kMainCount; displayMenu(); }
                else if (x>=164 && x<232) { soundPlay(SoundFx::Move); s_mainSel=(s_mainSel+1)%kMainCount; displayMenu(); }
                else if (x>=82 && x<158) { waitTouchLift(); enterMainEntry(s_mainSel); }
                return;
            }
            if (dy>28 || dy<-28) { // swipe = bonus only
                soundPlay(SoundFx::Move);
                int steps=max(1,abs(dy)/44);
                s_mainSel=constrain(s_mainSel+(dy<0?steps:-steps),0,kMainCount-1);
                displayMenu(); return;
            }
            if (x>=8 && x<232 && y>=58 && y<58+5*44) {
                int sel=s_mainScroll+(y-58)/44;
                if(sel>=0&&sel<kMainCount){ s_mainSel=sel; waitTouchLift(); enterMainEntry(sel); }
            }
        }
    }
}

void setup() {
#if defined(BOARD_NM_CYD_C5)
  // Mark 1.32 brownout: CPU is 240 from ROM; boot at 160, raise to
  // 240 in loop() once menu stable. Prev brownout = low-power boot
  // (BL cap, no boot sound, no bg radio, no NeoPixel) so a weak
  // battery reaches menu instead of looping. BOD left untouched.
  s_lowPowerBoot = (esp_reset_reason() == ESP_RST_BROWNOUT ||
                    esp_reset_reason() == ESP_RST_PWR_GLITCH);
  setCpuFrequencyMhz(160);
#endif
  /* Mark 1.10: DISPLAY FIRST. Hardware 1.7/1.8/1.9 all GREEN steady +
   * white screen, MAGENTA (after Serial.begin) never seen, though
   * MINIMAL with identical Serial.begin works. Serial.begin is now
   * AFTER the splash, removing it as a variable; colours held 400ms
   * so a reboot loop visibly cycles. Ladder: RED ctor -> MAGENTA
   * .ino globals -> GREEN setup -> WHITE pre-tft.init -> BLUE splash
   * -> YELLOW loading -> ORANGE SD -> PURPLE settings -> PINK menu
   * -> LIME touch -> OFF ready. No sound. */
#if defined(BOARD_NM_CYD_C5)
  pinMode(26, OUTPUT);      // Mark 1.16: hold speaker amp IO26 LOW (pop)
  digitalWrite(26, LOW);
#endif
  pinMode(BACKLIGHT_PIN, OUTPUT);
  digitalWrite(BACKLIGHT_PIN, LOW); // Mark 1.24: app owns BL, on after black frame
#if defined(BOARD_NM_CYD_C5)
  bootMark(4);
  bootLed(0, 12, 0); // GREEN: setup() reached (static init survived)
  bootMark(6);
  bootLed(12, 12, 12); // WHITE: about to call tft.init()
#endif
  tft.init();
#if defined(BOARD_NM_CYD_C5)
  bootMark(7);
#endif
  tft.setRotation(TFT_ROTATION); // NM-CYD-C5: 2 (portrait, panel mounted 180)
#if defined(BOARD_NM_CYD_C5)
  tft.invertDisplay(false); // Bruce panel truth (see Mark 1.8 notes)
  tft.fillScreen(FEATURE_BG); // Mark 1.24 first intentional frame before BL on
  setupTouchscreen(); // Mark 1.19: Bruce order - touch CS/driver up
                      // before SD mount, defaults until settings load
#endif
  /* Mark 1.20: diagnostic colour bars removed (BGR confirmed 1.12,
   * touch proven 1.19) — straight to splash, ~1.5 s faster boot. */
#if defined(BOARD_NM_CYD_C5)
  bootMark(8);
  bootLed(0, 0, 12); // BLUE: tft.init + splash done (display proven)
#endif
  Serial.begin(115200);
  delay(50);
#if defined(BOARD_NM_CYD_C5)
  bootMark(5);
  Serial.printf("[boot] " MORTALDIV_VERSION " start, reset_reason=%d rom_reason=0x%02lx boot_count=%lu prev_stage=%lu\n",
                (int)esp_reset_reason(), (unsigned long)s_resetReasonRom,
                (unsigned long)s_bootCount, (unsigned long)s_reportPrevStage);
#else
  Serial.println("[boot] " MORTALDIV_VERSION " start");
#endif
  Serial.println("[boot] backlight on, tft ok");
  settingsLoadSpeakerEarly(); // Mark 1.32 early brightness/speaker/autoscan
  const uint8_t blTarget = settings().brightness < 40 ? 40 : settings().brightness;
  const uint8_t blBoot = s_lowPowerBoot ? 80 : (blTarget > 128 ? 128 : blTarget);
  for (int bl = 10; bl <= blBoot; bl += 10) { setBrightness((uint8_t)bl); delay(15); }
  setBrightness(blBoot);
#if defined(BOARD_NM_CYD_C5)
  bootLed(12, 12, 0); // YELLOW: loading/logo next
#endif
  bootStage("loading/logo");

  applyThemeToPalette(settings().theme);

  tft.fillScreen(FEATURE_BG);

  Serial.println("[boot] loading/logo");
  soundInit(); // early settings already loaded above (Mark 1.32)
  // Mark 1.30 (Nabin): ONLY the skull, slowly, ~2.4 s, boot sound
  // composed to the same 2.4 s so sound and animation start and end
  // together. Old logo page removed completely.
  if (!s_lowPowerBoot) soundPlay(SoundFx::Boot); // Mark 1.32 shed load
  loading(120, UI_ICON, 0, 0, 2, true, false); // 10 frames x 120ms x 2 = 2.4s
  tft.fillScreen(FEATURE_BG);
#if defined(BOARD_NM_CYD_C5)
  /* Mark 1.27: if the previous boot ended abnormally, say why on
   * screen (Matrix green, 1.4 s) so a restart is diagnosable from a
   * photo/report instead of guesswork. Normal power-on shows nothing. */
  {
    const char* why = nullptr;
    switch (esp_reset_reason()) {  // distinguishes POWERON vs BROWNOUT
      case ESP_RST_BROWNOUT: why = "BROWNOUT"; break;
      case ESP_RST_PWR_GLITCH: why = "PWR-GLITCH"; break;
      case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT:
        why = "WATCHDOG"; break;
      case ESP_RST_CPU_LOCKUP: why = "LOCKUP"; break;
      case ESP_RST_PANIC: why = "PANIC"; break;
      default: break;  // POWERON/USB/SW: normal, show nothing
    }
    if (why) {
      tft.setTextFont(1); tft.setTextSize(1);
      tft.setTextColor(GREEN, FEATURE_BG);
      tft.setCursor(12, 292);
      tft.printf("prev reset: %s  boot #%lu  stage %lu%s", why, (unsigned long)s_bootCount, (unsigned long)s_reportPrevStage, s_lowPowerBoot ? "  LOW-PWR" : "");
      Serial.printf("[boot] prev abnormal reset: %s count=%lu\n", why,
                    (unsigned long)s_bootCount);
      delay(1400);
      tft.fillRect(0, 288, 240, 16, FEATURE_BG);
    }
  }
#endif

#if defined(BOARD_NM_CYD_C5)
  bootLed(12, 5, 0); // ORANGE: SD init next
#endif
  bootStage("SD init...");
  setBrightness(60); delay(100); // Mark 1.32 shed BL before SD inrush
  initSDCard(); bootMark(10);
  Serial.println("[boot] SD done");

#if BOARD_HAS_ESP32S3 || defined(BOARD_NM_CYD_C5)
#if defined(BOARD_NM_CYD_C5)
  bootLed(8, 0, 12); // PURPLE: settings load next
#endif
  bootStage("settings...");
  settingsLoad(); bootMark(11); // SD primary, NVS mirror fallback
#if defined(BOARD_NM_CYD_C5)
  setupTouchscreen(); // push loaded cal into Bruce driver (setTouch)
#endif
#else
  // Avoid SD mount via settingsLoad on v1 (same crash as step 3).
  settingsApplyBoardTouchDefaults();
  Serial.println("[boot] settings defaults (v1, SD deferred)");
#endif
  applyThemeToPalette(settings().theme);
  { // Mark 1.33 ramp only to the boot cap (128, or 80 after brownout)
    // on EVERY boot; full saved brightness only after powerStableTick.
    const uint8_t tgt = powerCapBrightness(
        settings().brightness < 40 ? 40 : settings().brightness);
    for (int bl = 60; bl < tgt; bl += 8) { setBrightness((uint8_t)bl); delay(20); }
    setBrightness(tgt);
  }

#if defined(BOARD_NM_CYD_C5)
  /* Mark 1.13 first-boot touch calibration (Nabin's request): no saved
   * calibration for the current profile (NM-CYD-C5-v10, explicit
   * touchCalibrated flag in SD+NVS) -> calibrate BEFORE the menu, save
   * SD+NVS, then continue. Later boots skip. Tools -> Touch Calibrate
   * still recalibrates any time. Powering off mid-calibration leaves
   * the flag unset, so it simply runs again next boot. */
  if (!settingsTouchCalibrated()) {
    Serial.println("[boot] first boot: touch calibration");
    bootStage("touch calibrate...");
    setupTouchscreen();
    feature_exit_requested = false;
    if (s_menuStableSinceMs == 0) s_menuStableSinceMs = millis(); // reaudit 3
    TouchCalib::setup();
    while (!feature_exit_requested) {
      TouchCalib::loop();
    }
    feature_exit_requested = false;
    feature_active = false;
    touchResetState();
    /* Wait (bounded) for the calibration finger to lift so no
     * leftover press state carries into menu polling. */
    {
      unsigned long t0 = millis();
      while (isTouchDownDismiss() && millis() - t0 < 2000) delay(20);
      touchResetState();
    }
    Serial.printf("[boot] touch calibration done cal X:[%u..%u] Y:[%u..%u] calibrated=%d\n",
                  settings().touchXMin, settings().touchXMax,
                  settings().touchYMin, settings().touchYMax,
                  (int)settingsTouchCalibrated());
    /* Mark 1.20: straight-into-Touch-Test diagnostic removed (touch
     * hardware-proven precise on Mark 1.19). Tools -> Touch Test stays. */
  } else {
    Serial.printf("[boot] saved touch cal X:[%u..%u] Y:[%u..%u]\n",
                  settings().touchXMin, settings().touchXMax,
                  settings().touchYMin, settings().touchYMax);
  }
#endif

#if HAS_PCF8574_BUTTONS
  if (!initPcf8574Buttons()) {
    Serial.println("PCF8574 buttons unavailable");
  }
#else
  Serial.println("PCF8574 buttons disabled for this board");
#endif

#if BOARD_HAS_ESP32S3
  ensureBleStackReady();
#else
  // Mark 1.25: NimBLE init deferred to bg task window / feature entry.
  Serial.println("[boot] BLE init deferred to background window");
#endif

#if FEATURE_BLE_DUCKY
  // Mark 1.2: Ducky::setup() deferred to feature entry (it only SD-mounts;
  // BLE HID starts in Ducky::enter()). Nothing NimBLE/SD at boot.
  bootStage("ducky deferred");
#endif

#if BOARD_HAS_ESP32S3 || defined(BOARD_NM_CYD_C5)
  // Mark 1.25: background scanner ON for C5. WiFi/BLE alternate
  // 20s windows (never scan simultaneously on single-core C5),
  // main-menu only, auto-scan setting respected.
  WifiScan::startBackgroundScanner();
  BleScan::startBackgroundScanner();
  startStatusBarTask();
#else
  // Keep boot lightweight on ESP32 — status bar updates from loop() instead.
#endif

  menu_initialized = false;
  currentBatteryVoltage = readBatteryVoltage();
#if defined(BOARD_NM_CYD_C5)
  bootLed(12, 6, 6); // PINK: menu draw next
#endif
  bootStage("menu...");
  displayMenu(); bootMark(12);
  drawStatusBar(currentBatteryVoltage, false);

#if defined(BOARD_NM_CYD_C5)
  bootLed(6, 12, 0); // LIME: touch setup next
#endif
  bootStage("touch...");
  setupTouchscreen();

  last_interaction_time = millis();
  // Mark 1.26: no menu beep; boot effect already played with skull
#if defined(BOARD_NM_CYD_C5)
  bootMark(9); // menu ready: clean boot
  // Mark 1.32 NeoPixel deferred to CPU-raise in loop() (stagger load)
#endif
  s_menuStableSinceMs = millis(); // Mark 1.33 stable-window start (menu up)
  // Mark 1.30: OTA rollback enabled in C5 libs; a freshly OTA'd
  // image boots PENDING_VERIFY and rolls back on next reset unless
  // marked valid. Menu reached = valid -- EXCEPT on a brownout /
  // pwr-glitch boot (Mark 1.33): a weak-supply boot must not cancel
  // rollback; the next clean boot marks it valid instead.
  if (!s_lowPowerBoot) {
    const esp_partition_t* run = esp_ota_get_running_partition();
    esp_ota_img_states_t st;
    if (run && esp_ota_get_state_partition(run, &st) == ESP_OK &&
        st == ESP_OTA_IMG_PENDING_VERIFY) {
      esp_ota_mark_app_valid_cancel_rollback();
      Serial.println("[ota] image marked valid (rollback cancelled)");
    }
  } else {
    Serial.println("[ota] brownout boot: rollback NOT cancelled");
  }
  Serial.printf("[boot] ready cpu=%uMHz psram=%u freePsram=%u freeHeap=%u\n",
                (unsigned)getCpuFrequencyMhz(), (unsigned)ESP.getPsramSize(),
                (unsigned)ESP.getFreePsram(), (unsigned)ESP.getFreeHeap()); // Mark 1.30 verify C5 specs
}

void loop() {
  powerStableTick(); // Mark 1.33 caps/CPU/NeoPixel once stable (also in features)
  tickMenuSkull(); // Mark 1.23
  { // Mark 1.31 apply theme only on accent/theme change
    static int s_lastAccent = -1;
    static int s_lastTheme = -1;
    if (s_lastAccent != (int)settings().accentColor ||
        s_lastTheme != (int)settings().theme) {
      s_lastAccent = (int)settings().accentColor;
      s_lastTheme = (int)settings().theme;
      applyThemeToPalette(settings().theme);
    }
  }
  /* Mark 1.27: background work cooperative on this (loop) task only.
   * loop() runs on the main menu; feature loops block handleButtons,
   * so these ticks pause inside features automatically. No extra
   * tasks racing TFT SPI / WiFi / NimBLE on the single-core C5. */
  if (!feature_active) { // Mark 1.0.0 Auto Scan also in submenus (was gated to death)
    WifiScan::backgroundTick();
    BleScan::backgroundTick();
    sdBackgroundTick();
  }
  handleButtons();
  updateStatusBar();
}
