#ifdef BISECT_BUILD
/* Mortal DIV Mark 1.10 BISECT builds — NM-CYD-C5.
 * Minimal display-first setup (proven path) + selected DIV translation
 * units linked in, so their global constructors / linked libs run, but
 * no DIV setup/menu code is called. If a variant shows the red splash,
 * every TU group in it is innocent; first variant that hangs at GREEN
 * (or cycles colours = reboot loop) contains the killer TU/group.
 * Colours are unambiguous and held 400ms each so a reboot loop is
 * visibly cycling, not steady: RED ctor(101) -> GREEN setup entry ->
 * WHITE before tft.init -> BLUE splash done. No sound. Serial.begin
 * only AFTER splash (removes Serial as a variable). */
#include <Arduino.h>
#include <PCF8574.h>
#include <TFT_eSPI.h>
#include "shared.h"
#include "esp_cpu.h"
#include "soc/gpio_reg.h"
#include "soc/soc.h"

#define NEOPIXEL_PIN 27

TFT_eSPI tft = TFT_eSPI();
PCF8574 pcf(PCF8574_I2C_ADDR);

static void ws2812Send(uint8_t r, uint8_t g, uint8_t b) {
  const uint8_t bytes[3] = {g, r, b}; // GRB
  pinMode(NEOPIXEL_PIN, OUTPUT);
  REG_WRITE(GPIO_OUT_W1TC_REG, (1u << NEOPIXEL_PIN));
  for (volatile int d = 0; d < 20000; d++) {}
  for (int i = 0; i < 3; i++) {
    for (int bit = 7; bit >= 0; bit--) {
      bool one = (bytes[i] >> bit) & 1;
      uint32_t start = esp_cpu_get_cycle_count();
      REG_WRITE(GPIO_OUT_W1TS_REG, (1u << NEOPIXEL_PIN));
      while ((uint32_t)(esp_cpu_get_cycle_count() - start) < (one ? 168u : 84u)) {}
      REG_WRITE(GPIO_OUT_W1TC_REG, (1u << NEOPIXEL_PIN));
      while ((uint32_t)(esp_cpu_get_cycle_count() - start) < 300u) {}
    }
  }
}

__attribute__((constructor(101))) static void earlyBootMarker() {
  pinMode(BACKLIGHT_PIN, OUTPUT);
  digitalWrite(BACKLIGHT_PIN, HIGH);
  ws2812Send(12, 0, 0); // RED: static init started
  // Busy-hold ~400ms so a reboot loop visibly cycles colours.
  uint32_t start = esp_cpu_get_cycle_count();
  while ((uint32_t)(esp_cpu_get_cycle_count() - start) < 96000000u) {}
}

SET_LOOP_TASK_STACK_SIZE(16 * 1024);

void setup() {
  pinMode(BACKLIGHT_PIN, OUTPUT);
  digitalWrite(BACKLIGHT_PIN, HIGH);
  ws2812Send(0, 12, 0); // GREEN: setup reached (static init survived)
  delay(400);
  ws2812Send(12, 12, 12); // WHITE: about to tft.init
  delay(400);
  tft.init();
  tft.setRotation(2);
  tft.invertDisplay(false);
  tft.fillScreen(TFT_RED);
  tft.setTextColor(TFT_WHITE, TFT_RED);
  tft.setTextDatum(TL_DATUM);
  tft.drawString("BISECT Mark 1.10-" BISECT_VARIANT, 10, 20, 4);
  tft.drawString("tft.init OK", 10, 56, 2);
  tft.drawString("touch the screen", 10, 90, 2);
  ws2812Send(0, 0, 12); // BLUE: splash done = this variant innocent
  Serial.begin(115200);
  delay(50);
  Serial.println("[bisect] Mark 1.10-" BISECT_VARIANT " splash done");
}

void loop() {
  uint16_t x = 0, y = 0;
  if (tft.getTouch(&x, &y)) {
    tft.fillRect(0, 260, 240, 60, TFT_BLUE);
    tft.setTextColor(TFT_WHITE, TFT_BLUE);
    char buf[32];
    snprintf(buf, sizeof(buf), "x=%u y=%u", x, y);
    tft.drawString(buf, 10, 280, 4);
    delay(200);
  }
  delay(20);
}
#endif // BISECT_BUILD
