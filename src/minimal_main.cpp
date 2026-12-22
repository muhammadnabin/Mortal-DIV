#ifdef MINIMAL_BUILD
/* Mortal DIV Mark 1.8 MINIMAL bisect build — NM-CYD-C5.
 * Same platform/board/libs/flags/partitions/merge as the DIV build, but
 * NO DIV globals/feature code: Serial + tft.init + red splash + touch
 * read loop only. Red screen + text = platform/display path proven,
 * fault is in DIV code/globals. White/loop = platform/flags/power.
 * Markers: NeoPixel RED in ctor(101) (backlight on), GREEN in setup,
 * BLUE after tft.init. Mark 1.8: NO sound/speaker at all (Nabin
 * 07:21), rotation 2 (1.7 photo was upside down at rotation 0),
 * invertDisplay(false) after tft.init (ST7789 init sends INVON;
 * Bruce nm-cyd-c5 forces inversion off — 1.7 white text showed
 * black and red splash showed yellow without it). */
#include <Arduino.h>
#include <TFT_eSPI.h>
#include "esp_cpu.h"
#include "soc/gpio_reg.h"
#include "soc/soc.h"

#define BACKLIGHT_PIN 25
#define NEOPIXEL_PIN 27

static TFT_eSPI tft;

/* WS2812 GRB byte order (standard); direct GPIO registers, ~0.4ms,
 * interrupts never disabled. 240MHz: T0H 84cyc, T1H 168cyc, period 300cyc. */
static void ws2812Send(uint8_t r, uint8_t g, uint8_t b) {
  const uint8_t bytes[3] = {g, r, b};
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
}

SET_LOOP_TASK_STACK_SIZE(16 * 1024);

void setup() {
  pinMode(BACKLIGHT_PIN, OUTPUT);
  digitalWrite(BACKLIGHT_PIN, HIGH);
  ws2812Send(0, 12, 0); // GREEN: setup reached
  Serial.begin(115200);
  delay(50);
  Serial.println("[minimal] Mark 1.8 MINIMAL start");
  Serial.println("[minimal] tft.init");
  tft.init();
  tft.setRotation(2); // portrait, panel mounted 180 (1.7 was upside down)
  tft.invertDisplay(false); // match Bruce: ST7789 INVON off
  tft.fillScreen(TFT_RED);
  tft.setTextColor(TFT_WHITE, TFT_RED);
  tft.setTextDatum(TL_DATUM);
  tft.drawString("MINIMAL Mark 1.8", 10, 20, 4);
  tft.drawString("tft.init OK", 10, 56, 2);
  tft.drawString("touch the screen", 10, 90, 2);
  ws2812Send(0, 0, 12); // BLUE: tft.init done
  Serial.println("[minimal] splash done, touch loop");
}

void loop() {
  uint16_t x = 0, y = 0;
  if (tft.getTouch(&x, &y)) {
    Serial.printf("[minimal] touch x=%u y=%u\n", x, y);
    tft.fillRect(0, 260, 240, 60, TFT_BLUE);
    tft.setTextColor(TFT_WHITE, TFT_BLUE);
    char buf[32];
    snprintf(buf, sizeof(buf), "x=%u y=%u", x, y);
    tft.drawString(buf, 10, 280, 4);
    delay(200);
  }
  delay(20);
}

#endif // MINIMAL_BUILD
