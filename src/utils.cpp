#include <SD.h>
#include <SPI.h>
#include <algorithm>
#include <cmath>
#include <vector>
#include "driver/gpio.h"
#include "esp_system.h" // esp_reset_reason (System Monitor diagnostics)
#include "Touchscreen.h"
#include "config.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "icon.h"
#include "gps.h"
#include "shared.h"
#include "sound.h"
#include "utils.h"


bool notificationVisible = false;
static bool notificationHasSave = false;
static int notifX, notifY, notifWidth, notifHeight;
static int closeButtonX, closeButtonY, closeButtonSize = 16;
static int okButtonX, okButtonY, okButtonWidth = 84, okButtonHeight = 24;
static int saveButtonX, saveButtonY, saveButtonWidth = 84, saveButtonHeight = 24;

static char s_notifTitleCache[64];
static char s_notifMsgCache[400];
static bool s_notifShowSaveCache = false;

/** Wrapped line count for modal text (font 1, size 1 — must match draw path). */
static int countWrappedNotifLines(const String& msgIn, int innerPixelW) {
  tft.setTextFont(1);
  tft.setTextSize(1);
  String msg = msgIn;
  msg.trim();
  int lines = 0;
  while (msg.length() > 0 && lines < 48) {
    int lineEnd = msg.length();
    while (lineEnd > 0 && tft.textWidth(msg.substring(0, lineEnd)) > innerPixelW) {
      lineEnd--;
    }
    if (lineEnd <= 0) {
      ++lines;
      break;
    }
    if (lineEnd < msg.length()) {
      const int lastSpace = msg.substring(0, lineEnd).lastIndexOf(' ');
      if (lastSpace > 0) {
        lineEnd = lastSpace;
      }
    }
    ++lines;
    msg = msg.substring(lineEnd);
    msg.trim();
  }
  return lines;
}

static size_t decodeObfTo(char* out, size_t outSize, const uint8_t* in, size_t inLen, uint8_t key) {
  if (!out || outSize == 0) return 0;
  size_t n = inLen;
  if (n > outSize - 1) n = outSize - 1;
  for (size_t i = 0; i < n; ++i) out[i] = (char)(in[i] ^ key);
  out[n] = '\0';
  return n;
}

void tftPrintObf(const uint8_t* data, size_t len, uint8_t key) {
  char buf[96];
  decodeObfTo(buf, sizeof(buf), data, len, key);
  tft.print(buf);
}

void tftPrintlnObf(const uint8_t* data, size_t len, uint8_t key) {
  char buf[96];
  decodeObfTo(buf, sizeof(buf), data, len, key);
  tft.println(buf);
}

void serialPrintObf(const uint8_t* data, size_t len, bool newline, uint8_t key) {
  char buf[128];
  decodeObfTo(buf, sizeof(buf), data, len, key);
  if (newline) Serial.println(buf);
  else Serial.print(buf);
}

static inline bool inRect(int x, int y, int rx, int ry, int rw, int rh) {
  return x >= rx && x < (rx + rw) && y >= ry && y < (ry + rh);
}

static void drawNotificationInternal(const char* title, const char* message, bool showSave) {
    snprintf(s_notifTitleCache, sizeof(s_notifTitleCache), "%s", title ? title : "");
    snprintf(s_notifMsgCache, sizeof(s_notifMsgCache), "%s", message ? message : "");
    s_notifShowSaveCache = showSave;
    notificationHasSave = showSave;

    const int scrW = tft.width();
    const int scrH = tft.height();
    notifWidth = (scrW > 232) ? 224 : (scrW - 16);
    if (notifWidth < 160) {
        notifWidth = 160;
    }

    const int messageBoxWidth = notifWidth - 10;
    const int innerTextW = messageBoxWidth - 6;
    const int lineH = 12;
    const int footH = showSave ? 40 : 30;
    const int topBand = 25;

    tft.setTextFont(1);
    tft.setTextSize(1);
    String msgProbe = message ? String(message) : String("");
    msgProbe.trim();
    int lineCount = countWrappedNotifLines(msgProbe, innerTextW);
    if (lineCount < 2) {
        lineCount = 2;
    }
    const int maxLinesByScreen = (scrH - topBand - footH - 14) / lineH;
    int useLines = lineCount;
    if (useLines > maxLinesByScreen) {
        useLines = maxLinesByScreen > 2 ? maxLinesByScreen : 2;
    }

    const int messageBoxHeight = 8 + useLines * lineH;
    notifHeight = topBand + messageBoxHeight + footH;
    if (notifHeight > scrH - 8) {
        notifHeight = scrH - 8;
        const int availBody = notifHeight - topBand - footH;
        useLines = (availBody - 8) / lineH;
        if (useLines < 2) {
            useLines = 2;
        }
    }
    notifX = (scrW - notifWidth) / 2;
    notifY = (scrH - notifHeight) / 2;
    if (notifY < 4) {
        notifY = 4;
    }

    tft.fillRect(notifX-2, notifY+2, notifWidth, notifHeight, MortalUI::CYAN);
    tft.fillRect(notifX+2, notifY-2, notifWidth, notifHeight, MortalUI::YELLOW);
    tft.fillRect(notifX, notifY, notifWidth, notifHeight, UI_FG);
    tft.drawRect(notifX, notifY, notifWidth, notifHeight, GREEN);
    tft.fillRect(notifX, notifY, notifWidth, 20, GREEN);

    tft.setTextColor(TFT_BLACK, UI_ICON); // Mark 1.25 readable
    tft.setTextSize(1);
    tft.setCursor(notifX + 6, notifY + 5);
    { String tt = title ? title : "";
      while (tt.length() > 0 && tft.textWidth(tt) > notifWidth - 34) tt.remove(tt.length() - 1);
      tft.print(tt); } // Mark 1.25 title never under X

    closeButtonX = notifX + notifWidth - closeButtonSize - 6;
    closeButtonY = notifY + 3;
    tft.fillRect(closeButtonX, closeButtonY, closeButtonSize, closeButtonSize, UI_ICON);
    tft.setTextColor(TFT_BLACK, UI_ICON);
    tft.setCursor(closeButtonX + 5, closeButtonY + 4);
    tft.print("X");

    int messageBoxX = notifX + 5;
    int messageBoxY = notifY + 25;
    const int messageBoxDrawH = notifHeight - topBand - footH;
    tft.fillRect(messageBoxX, messageBoxY, messageBoxWidth, messageBoxDrawH , TFT_BLACK);
    tft.setTextColor(0xC7F2, FEATURE_BG); // Mark 1.25 was BLACK on BLACK (unreadable)

    {
      const int maxY = messageBoxY + messageBoxDrawH - lineH;
      String msg = message ? String(message) : String("");
      msg.trim();
      int cursorX = messageBoxX + 3;
      int cursorY = messageBoxY + 4;
      while (msg.length() > 0 && cursorY <= maxY) {
        int lineEnd = msg.length();
        while (lineEnd > 0 && tft.textWidth(msg.substring(0, lineEnd)) > innerTextW) {
          lineEnd--;
        }
        if (lineEnd <= 0) {
          break;
        }
        if (lineEnd < msg.length()) {
          int lastSpace = msg.substring(0, lineEnd).lastIndexOf(' ');
          if (lastSpace > 0) {
            lineEnd = lastSpace;
          }
        }
        tft.setCursor(cursorX, cursorY);
        tft.print(msg.substring(0, lineEnd));
        msg = msg.substring(lineEnd);
        msg.trim();
        cursorY += lineH;
      }

      if (msg.length() > 0) {
        tft.setCursor(cursorX, maxY);
        tft.print("...");
      }
    }

    int btnY = notifY + notifHeight - 25;
    if (showSave) {
      okButtonWidth = 72;
      saveButtonWidth = 72;
      okButtonHeight = saveButtonHeight = 20;
      okButtonX = notifX + 10;
      saveButtonX = notifX + notifWidth - 10 - saveButtonWidth;
      okButtonY = saveButtonY = btnY;

      tft.fillRect(okButtonX, okButtonY, okButtonWidth, okButtonHeight, UI_FG);
      tft.drawRect(okButtonX, okButtonY, okButtonWidth, okButtonHeight, UI_LINE);
      tft.drawLine(okButtonX, okButtonY, okButtonX + okButtonWidth, okButtonY , TFT_BLACK);
      tft.drawLine(okButtonX, okButtonY, okButtonX, okButtonY + okButtonHeight , TFT_BLACK);
      tft.setTextColor(UI_ICON, UI_FG); // Mark 1.25 readable
      tft.setCursor(okButtonX + 28, okButtonY + 5);
      tft.print("OK");

      tft.fillRect(saveButtonX, saveButtonY, saveButtonWidth, saveButtonHeight, GREEN);
      tft.drawRect(saveButtonX, saveButtonY, saveButtonWidth, saveButtonHeight, UI_LINE);
      tft.drawLine(saveButtonX, saveButtonY, saveButtonX + saveButtonWidth, saveButtonY , TFT_BLACK);
      tft.drawLine(saveButtonX, saveButtonY, saveButtonX, saveButtonY + saveButtonHeight , TFT_BLACK);
      tft.setTextColor(TFT_BLACK, GREEN);
      tft.setCursor(saveButtonX + 18, saveButtonY + 5);
      tft.print("SAVE");
    } else {
      okButtonWidth = 72;
      okButtonHeight = 20;
      okButtonX = notifX + (notifWidth - okButtonWidth) / 2;
      okButtonY = btnY;
      tft.fillRect(okButtonX, okButtonY, okButtonWidth, okButtonHeight, UI_FG);
      tft.drawRect(okButtonX, okButtonY, okButtonWidth, okButtonHeight, UI_LINE);
      tft.drawLine(okButtonX, okButtonY, okButtonX + okButtonWidth, okButtonY , TFT_BLACK);
      tft.drawLine(okButtonX, okButtonY, okButtonX, okButtonY + okButtonHeight , TFT_BLACK);
      tft.setTextColor(UI_ICON, UI_FG); // Mark 1.25 readable
      tft.setCursor(okButtonX + 28, okButtonY + 5);
      tft.print("OK");
    }

    notificationVisible = true;
}

void showNotificationActions(const char* title, const char* message, bool showSave) {
    soundPlay(SoundFx::Detect); // Mark 1.31 cue (was silent)
    drawNotificationInternal(title, message, showSave);
}

void showNotification(const char* title, const char* message) {
    // Mark 1.31: not every notice is an error; Detect cue, Error
    // reserved for real failures at call sites that play it.
    soundPlay(SoundFx::Detect);
    drawNotificationInternal(title, message, false);
}

void hideNotification() {
    applyThemeToPalette(settings().theme);
    tft.fillRect(notifX, notifY, notifWidth, notifHeight, UI_BG);
    notificationVisible = false;
}

bool isNotificationVisible() { return notificationVisible; }

void notificationRedrawIfVisible() {
    if (!notificationVisible) {
        return;
    }
    drawNotificationInternal(s_notifTitleCache, s_notifMsgCache, s_notifShowSaveCache);
}

NotificationAction notificationHandleTouch(int x, int y) {
  if (!notificationVisible) return NotificationAction::None;

  if (inRect(x, y, closeButtonX, closeButtonY, closeButtonSize, closeButtonSize)) {
    soundPlay(SoundFx::Back); // Mark 1.31
    hideNotification();
    return NotificationAction::Close;
  }
  if (inRect(x, y, okButtonX, okButtonY, okButtonWidth, okButtonHeight)) {
    soundPlay(SoundFx::Select);
    hideNotification();
    return NotificationAction::Ok;
  }
  if (notificationHasSave && inRect(x, y, saveButtonX, saveButtonY, saveButtonWidth, saveButtonHeight)) {
    soundPlay(SoundFx::Success);
    hideNotification();
    return NotificationAction::Save;
  }
  return NotificationAction::None;
}

void printWrappedText(int x, int y, int maxWidth, const char* text) {
    String message = text;
    int cursorX = x, cursorY = y;

    while (message.length() > 0) {
        int lineEnd = message.length();

        while (tft.textWidth(message.substring(0, lineEnd)) > maxWidth) {
            lineEnd--;
        }

        if (lineEnd < message.length()) {
            int lastSpace = message.substring(0, lineEnd).lastIndexOf(' ');
            if (lastSpace > 0) lineEnd = lastSpace;
        }

        tft.setCursor(cursorX, cursorY);
        tft.print(message.substring(0, lineEnd));

        message = message.substring(lineEnd);
        message.trim();

        cursorY += 15;
    }
}

namespace MortalUI {
void gridBg(int y0,int y1){
  if(y1<0) y1=tft.height();
  tft.fillRect(0,y0,tft.width(),y1-y0,UI_BG);
  for(int x=0;x<tft.width();x+=16) tft.drawFastVLine(x,y0,y1-y0,GRID);
  for(int y=y0-(y0%16);y<y1;y+=16) if(y>=y0) tft.drawFastHLine(0,y,tft.width(),GRID);
  // sparse matrix ticks (deterministic, no flicker/animation cost)
  for(int i=0;i<28;i++){int x=(i*53)%232+4; int y=y0+((i*97)%max(1,y1-y0-8)); tft.fillRect(x,y,2,5,(i%7==0)?YELLOW:0x03E0);}
}
void panel(int x,int y,int w,int h,bool selected,uint16_t edge){
  if(!edge) edge=selected?GREEN:UI_LINE;
  uint16_t fill=selected?0x0145:PANEL;
  tft.fillRect(x+6,y,w-12,h,fill); tft.fillRect(x,y+6,w,h-12,fill);
  tft.drawFastHLine(x+6,y,w-12,edge); tft.drawFastHLine(x+6,y+h-1,w-12,edge);
  tft.drawFastVLine(x,y+6,h-12,edge); tft.drawFastVLine(x+w-1,y+6,h-12,edge);
  tft.drawLine(x,y+6,x+6,y,edge); tft.drawLine(x+w-7,y,x+w-1,y+6,edge);
  tft.drawLine(x,y+h-7,x+6,y+h-1,edge); tft.drawLine(x+w-7,y+h-1,x+w-1,y+h-7,edge);
  if(selected){tft.fillRect(x,y+6,3,h-12,GREEN); tft.fillRect(x+w-4,y+6,2,10,CYAN); tft.fillRect(x+w-4,y+h-16,2,10,YELLOW);}
}
void glitchText(int x,int y,const char* text,uint8_t font){
  tft.setTextFont(font); tft.setTextSize(1);
  tft.setTextColor(CYAN,UI_BG); tft.setCursor(x+1,y); tft.print(text);
  tft.setTextColor(YELLOW,UI_BG); tft.setCursor(x-1,y+1); tft.print(text);
  tft.setTextColor(GREEN,UI_BG); tft.setCursor(x,y); tft.print(text);
}
void header(const char* title,const char* sub){
  tft.fillRect(0,20,tft.width(),34,UI_BG);
  for(int x=0;x<tft.width();x+=16) tft.drawFastVLine(x,20,34,GRID);
  glitchText(12,24,title,2);
  if(sub){tft.setTextFont(1);tft.setTextColor(CYAN,UI_BG);tft.setCursor(13,43);tft.print(sub);}
  tft.drawFastHLine(0,53,tft.width(),GREEN); tft.drawFastHLine(0,54,72,CYAN); tft.drawFastHLine(168,54,72,YELLOW);
}
void chip(int x,int y,const char* text,uint16_t color){
  tft.setTextFont(1); int w=tft.textWidth(text)+12;
  tft.fillRoundRect(x,y,w,14,7,PANEL); tft.drawRoundRect(x,y,w,14,7,color);
  tft.setTextColor(color,PANEL); tft.setCursor(x+6,y+4); tft.print(text);
}
}
namespace FeatureUI {

#ifndef FEATURE_TEXT
#define FEATURE_TEXT ORANGE
#endif

static inline uint16_t btnFill(ButtonStyle style, bool pressed, bool disabled) {
  if (disabled) return UI_LINE;
  if (pressed)  return UI_FG;
  switch (style) {
    case ButtonStyle::Primary:   return FEATURE_TEXT;
    case ButtonStyle::Secondary: return UI_FG;
    case ButtonStyle::Danger:    return RED; // Mark 1.33 was UI_WARN (cyan = Primary)
  }
  return UI_FG;
}

static inline uint16_t btnBorder(ButtonStyle style, bool disabled) {
  if (disabled) return UI_LINE;
  switch (style) {
    case ButtonStyle::Primary:   return GREEN;
    case ButtonStyle::Secondary: return MortalUI::CYAN;
    case ButtonStyle::Danger:    return RED; // Mark 1.33 distinct from Primary
  }
  return FEATURE_TEXT;
}

static inline uint16_t btnText(ButtonStyle style, bool disabled, bool pressed = false) {
  if (disabled || pressed) return UI_TEXT; // Mark 1.25 pressed fill is dark

  switch (style) {
    case ButtonStyle::Secondary: return UI_ICON;
    case ButtonStyle::Primary:   return FEATURE_BG;
    case ButtonStyle::Danger:    return WHITE; // Mark 1.33 readable on red
  }
  return UI_ICON;
}

void drawFooterBg() {

  MortalUI::gridBg(tft.height()-FOOTER_H,tft.height());
  tft.drawFastHLine(0,tft.height()-FOOTER_H,tft.width(),GREEN);
}

void drawButtonRect(int x, int y, int w, int h,
                    const char* label,
                    ButtonStyle style,
                    bool pressed,
                    bool disabled,
                    uint8_t font) {
  if (!label) label = "";
  int r = h / 2;
  if (r > 6) r = 6;
  if (r < 0) r = 0;
  uint16_t fill = btnFill(style, pressed, disabled);
  uint16_t edge = btnBorder(style, disabled);
  uint16_t txt  = btnText(style, disabled, pressed);

  (void)r; // Mortal DIV chamfered neon button
  tft.fillRect(x+5,y,w-10,h,fill); tft.fillRect(x,y+5,w,h-10,fill);
  tft.drawFastHLine(x+5,y,w-10,edge); tft.drawFastHLine(x+5,y+h-1,w-10,edge);
  tft.drawFastVLine(x,y+5,h-10,edge); tft.drawFastVLine(x+w-1,y+5,h-10,edge);
  tft.drawLine(x,y+5,x+5,y,edge); tft.drawLine(x+w-6,y,x+w-1,y+5,edge);
  tft.drawLine(x,y+h-6,x+5,y+h-1,edge); tft.drawLine(x+w-6,y+h-1,x+w-1,y+h-6,edge);
  if(style==ButtonStyle::Secondary && !disabled){tft.fillRect(x+5,y+h-3,18,2,MortalUI::CYAN); tft.fillRect(x+w-23,y+1,18,2,MortalUI::YELLOW);}

  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(txt, fill);

  tft.drawString(label, x + w/2, y + h/2, font);

  tft.setTextDatum(TL_DATUM);
  tft.setTextFont(1);
  tft.setTextSize(1);
  tft.setTextColor(UI_TEXT, FEATURE_BG);
}

void layoutFooter3(Button (&btns)[3],
                   const char* l0, ButtonStyle s0,
                   const char* l1, ButtonStyle s1,
                   const char* l2, ButtonStyle s2,
                   bool d0, bool d1, bool d2) {
  int availW = tft.width() - 2*PAD_X;
  int w = (availW - 2*GAP_X) / 3;
  int y = tft.height() - FOOTER_H + (FOOTER_H - BTN_H)/2;
  int x0 = PAD_X;
  int x1 = x0 + w + GAP_X;
  int x2 = x1 + w + GAP_X;
  btns[0] = {(int16_t)x0,(int16_t)y,(int16_t)w,(int16_t)BTN_H,l0,s0,d0};
  btns[1] = {(int16_t)x1,(int16_t)y,(int16_t)w,(int16_t)BTN_H,l1,s1,d1};
  btns[2] = {(int16_t)x2,(int16_t)y,(int16_t)w,(int16_t)BTN_H,l2,s2,d2};
}

void layoutFooter2(Button (&btns)[2],
                   const char* l0, ButtonStyle s0,
                   const char* l1, ButtonStyle s1,
                   bool d0, bool d1) {
  int availW = tft.width() - 2*PAD_X;
  int w = (availW - GAP_X) / 2;
  int y = tft.height() - FOOTER_H + (FOOTER_H - BTN_H)/2;
  int x0 = PAD_X;
  int x1 = x0 + w + GAP_X;
  btns[0] = {(int16_t)x0,(int16_t)y,(int16_t)w,(int16_t)BTN_H,l0,s0,d0};
  btns[1] = {(int16_t)x1,(int16_t)y,(int16_t)w,(int16_t)BTN_H,l1,s1,d1};
}

void layoutFooter4(Button (&btns)[4],
                   const char* l0, ButtonStyle s0,
                   const char* l1, ButtonStyle s1,
                   const char* l2, ButtonStyle s2,
                   const char* l3, ButtonStyle s3,
                   bool d0, bool d1, bool d2, bool d3) {
  int availW = tft.width() - 2*PAD_X;
  int w = (availW - 3*GAP_X) / 4;
  int y = tft.height() - FOOTER_H + (FOOTER_H - BTN_H)/2;
  int x0 = PAD_X;
  int x1 = x0 + w + GAP_X;
  int x2 = x1 + w + GAP_X;
  int x3 = x2 + w + GAP_X;
  btns[0] = {(int16_t)x0,(int16_t)y,(int16_t)w,(int16_t)BTN_H,l0,s0,d0};
  btns[1] = {(int16_t)x1,(int16_t)y,(int16_t)w,(int16_t)BTN_H,l1,s1,d1};
  btns[2] = {(int16_t)x2,(int16_t)y,(int16_t)w,(int16_t)BTN_H,l2,s2,d2};
  btns[3] = {(int16_t)x3,(int16_t)y,(int16_t)w,(int16_t)BTN_H,l3,s3,d3};
}

void layoutFooter1(Button& btn, const char* label, ButtonStyle style, bool disabled) {
  int x = PAD_X;
  int w = tft.width() - 2*PAD_X;
  int y = tft.height() - FOOTER_H + (FOOTER_H - BTN_H)/2;
  btn = {(int16_t)x,(int16_t)y,(int16_t)w,(int16_t)BTN_H,label,style,disabled};
}

void layoutFooter5(Button (&btns)[5],
                   const char* l0, ButtonStyle s0,
                   const char* l1, ButtonStyle s1,
                   const char* l2, ButtonStyle s2,
                   const char* l3, ButtonStyle s3,
                   const char* l4, ButtonStyle s4,
                   bool d0, bool d1, bool d2, bool d3, bool d4) {
  int availW = tft.width() - 2*PAD_X;
  int w = (availW - 4*GAP_X) / 5;
  int y = tft.height() - FOOTER_H + (FOOTER_H - BTN_H)/2;
  int x0 = PAD_X;
  int x1 = x0 + w + GAP_X;
  int x2 = x1 + w + GAP_X;
  int x3 = x2 + w + GAP_X;
  int x4 = x3 + w + GAP_X;
  btns[0] = {(int16_t)x0,(int16_t)y,(int16_t)w,(int16_t)BTN_H,l0,s0,d0};
  btns[1] = {(int16_t)x1,(int16_t)y,(int16_t)w,(int16_t)BTN_H,l1,s1,d1};
  btns[2] = {(int16_t)x2,(int16_t)y,(int16_t)w,(int16_t)BTN_H,l2,s2,d2};
  btns[3] = {(int16_t)x3,(int16_t)y,(int16_t)w,(int16_t)BTN_H,l3,s3,d3};
  btns[4] = {(int16_t)x4,(int16_t)y,(int16_t)w,(int16_t)BTN_H,l4,s4,d4};
}

int hit(const Button* btns, int n, int x, int y) {
  for (int i = 0; i < n; ++i) {
    const auto& b = btns[i];
    if (b.disabled) continue; // Mark 1.33 disabled buttons are not tappable
    if (x >= b.x && x <= (b.x + b.w) && y >= b.y && y <= (b.y + b.h)) return i;
  }
  return -1;
}

}

unsigned long lastStatusBarUpdate = 0;
const int STATUS_BAR_UPDATE_INTERVAL = 2000;
float lastBatteryVoltage = 0.0;
bool sdCardPresent = false;
bool lastSdCardState = false;

static TaskHandle_t statusBarTaskHandle = nullptr;
static volatile bool statusBarDirty = true;
static constexpr uint32_t kStatusBarWardBlinkHalfMs = 900;

void requestStatusBarRedraw() {
  statusBarDirty = true;
}

const float R1 = 100000.0;
const float R2 = 100000.0;

float readBatteryVoltage()
{
#if BATTERY_ADC_PIN < 0
  // Mark 1.10: no battery ADC on this board (NM-CYD-C5). Calling
  // analogReadMilliVolts(-1/255) crashes in __analogInit — this was
  // the 1.7/1.8/1.9 boot-loop root cause via a global initializer.
  return 0.0f;
#else
  static bool adcInitialized = false;

  if (!adcInitialized)
  {
    analogSetPinAttenuation(BATTERY_ADC_PIN, ADC_11db);
    adcInitialized = true;
  }

  const int sampleCount = 16;
  uint32_t sum = 0;

  for (int i = 0; i < sampleCount; i++)
  {
    sum += analogReadMilliVolts(BATTERY_ADC_PIN);
    delayMicroseconds(500);
  }

  float avgMv = sum / (float)sampleCount;

  return (avgMv / 1000.0f) * 2.0f;
#endif
}

float readInternalTemperature() {
  float temperature = temperatureRead();
  return temperature;
}

/* Mark 1.27: flag-only, safe from ANY task. The Mark 1.25 version
 * called isSDCardAvailable() (full SD.begin/FatFS mount on the shared
 * display SPI bus) + SD.cardType() from statusBarTask, whose stack is
 * only 2048 B. FatFS mount needs far more stack than that, and it raced
 * TFT drawing on the same SPI peripheral with no mutex. With no card
 * inserted (Nabin's test) that fired every 15 s in the menu ->
 * stack-overflow/SPI-assert panic -> automatic restart, repeatedly.
 * Mount attempts now happen in sdBackgroundTick() on the loop task. */
bool sdFsMounted();  // defined with s_sdFsMounted below
void updateSdCardStatus() {
#ifdef SD_CD
  bool cardDetected = !digitalRead(SD_CD);
#elif defined(BOARD_NM_CYD_C5)
  bool cardDetected = sdFsMounted();  // volatile flag read only, no SPI
#else
  bool cardDetected = true;
#endif

  if (cardDetected != lastSdCardState) {
    sdCardPresent = cardDetected;
    lastSdCardState = cardDetected;

    Serial.println(sdCardPresent ? "SD Card detected" : "SD Card removed");
    requestStatusBarRedraw();
  }
}

static bool statusBarBatteryMeaningfulChange(int newPct, int oldPct, bool force) {
  if (force || oldPct == -1) {
    return true;
  }
  if (newPct <= 25 || oldPct <= 25) {
    return newPct != oldPct;
  }
  const int d = newPct - oldPct;
  return (d >= 3 || d <= -3);
}

static int statusBarTempBand(float t) {
  if (fabs(static_cast<double>(t) - 53.33) < 0.51) {
    return 1;
  }
  if (t > 55.f) {
    return 2;
  }
  return 0;
}

void drawStatusBar(float batteryVoltage, bool forceUpdate, bool bottomSeparator) {
  static int lastBatteryPercentage = -1;
  static int lastWifiHalf          = -100000;
  static int lastBleHalf           = -100000;
  static int lastTempBand          = -100;
  static int lastSdSnap            = -1;
  static bool lastWardGpsIcon      = false;
  static uint32_t lastWardBlinkPhase = 0;
  static int lastScanPhase         = -1;

  int batteryPercentage = ::map(batteryVoltage * 100, 300, 420, 0, 100);
  batteryPercentage = constrain(batteryPercentage, 0, 100);

  int wifiDevices = 0;
  int bleDevices  = 0;

  wifiDevices = WifiScan::getLastCount();
  bleDevices  = BleScan::getLastCount();

  const int wifiHalf = wifiDevices; // Mark 1.34 exact count (was /2, hid changes)
  const int bleHalf  = bleDevices;

  const bool wardGpsIcon = GpsWardriver::statusBarGpsIconActive();
  const uint32_t wardBlinkPhase =
      wardGpsIcon ? (millis() / kStatusBarWardBlinkHalfMs) : 0u;
  const bool wardSatVisible =
      wardGpsIcon && ((wardBlinkPhase & 1u) == 0u);

  // Mark 1.30: temperature icon removed (Nabin: useless). On C5
  // temperatureRead() returns the fixed 53.33 sentinel, so the icon
  // never carried information; polling it also cost status redraws.
  const int tempBand         = 0;
  const int sdSnap           = sdCardPresent ? 1 : 0;

  const bool battCh =
      statusBarBatteryMeaningfulChange(batteryPercentage, lastBatteryPercentage, forceUpdate);
  const int scanPhase = autoScanAnyRunning() ? (int)((millis() / 400u) % 4u) : -1;
  const bool wardBlinkOnly =
      !forceUpdate && scanPhase == lastScanPhase && wardGpsIcon && lastWardGpsIcon &&
      (wardBlinkPhase != lastWardBlinkPhase) && !battCh && wifiHalf == lastWifiHalf &&
      bleHalf == lastBleHalf && tempBand == lastTempBand && sdSnap == lastSdSnap;

  if (wardBlinkOnly) {
    constexpr int kBarH   = 20;
    constexpr int kY      = 4;
    constexpr int kIconY  = kY - 2;
    constexpr int kIconW  = 16;
    constexpr int kGap    = 3;
    constexpr int kBleIx  = 130;
    constexpr int kBleDrawX = kBleIx + 25;
    const int wardGpsX    = kBleDrawX - kGap - kIconW;
    if (wardSatVisible) {
      tft.drawBitmap(wardGpsX, kIconY, bitmap_icon_satellite, kIconW, kIconW, GREEN); // Mark 1.22
    } else {
      tft.fillRect(wardGpsX, kIconY, kIconW, kIconW, UI_BG);
    }
    if (bottomSeparator) {
      tft.drawFastHLine(0, kBarH - 1, tft.width(), UI_LINE); // Mark 1.25 theme
    }
    lastWardBlinkPhase = wardBlinkPhase;
    return;
  }

  if (battCh || wifiHalf != lastWifiHalf || bleHalf != lastBleHalf || tempBand != lastTempBand ||
      sdSnap != lastSdSnap || scanPhase != lastScanPhase || wardGpsIcon != lastWardGpsIcon ||
      (wardGpsIcon && wardBlinkPhase != lastWardBlinkPhase) || forceUpdate) {
    int barHeight = 20;
    int x = 7;
    int y = 4;

    MortalUI::gridBg(0,barHeight); tft.drawFastHLine(0,barHeight-1,tft.width(),GREEN);

#if !defined(BOARD_NM_CYD_C5)
    // NM-CYD-C5 has no battery ADC: no battery icon/percentage anywhere
    // in the UI (Nabin, Mark 1.11).
    tft.drawRoundRect(x, y, 22, 10, 2, TFT_WHITE);
    tft.fillRect(x + 22, y + 3, 2, 4, TFT_WHITE);

    int batteryLevelWidth = ::map(batteryPercentage, 0, 100, 0, 20);
    uint16_t batteryColor = (batteryPercentage > 20) ? GREEN : TFT_RED;
    tft.fillRoundRect(x + 2, y + 2, batteryLevelWidth, 6, 1, batteryColor);

    tft.setCursor(x + 30, y + 2);
    tft.setTextColor(GREEN, UI_LABLE);
    tft.setTextFont(1);
    tft.setTextSize(1);
    tft.print(String(batteryPercentage) + "%");
#endif

    const int iconW         = 16;
    const int gap           = 3;
    const int wifiBarsWidth = 24;

    const int bleIconX      = 130;
    const int bleTextX      = bleIconX + iconW + gap;
    const int wifiBarsX     = bleTextX + 12 + gap;
    const int sdIconX       = wifiBarsX + wifiBarsWidth + gap; // Mark 1.30 temp icon gone
    int iconY               = y - 2;

    // Mark 1.30: redundant second fillRect over same pixels removed

    const int bleDrawX = bleIconX + 25;
    if (wardSatVisible) {
      const int wardGpsX = bleDrawX - gap - iconW;
      tft.drawBitmap(wardGpsX, iconY, bitmap_icon_satellite, iconW, iconW, GREEN); // Mark 1.22
    }

    uint16_t wifiColor = (wifiDevices > 0) ? GREEN : UI_DIM_TEXT; // Mark 1.25
    uint16_t bleColor  = (bleDevices  > 0) ? GREEN  : UI_DIM_TEXT; // Mark 1.25 theme, was white

    int wifiStrength = 0;
    if (wifiDevices > 0) {

      wifiStrength = constrain(::map(wifiDevices, 0, 15, 0, 100), 0, 100);
    }

    int wifiX = wifiBarsX + 10;
    int wifiY = y + 11;

    for (int i = 0; i < 4; i++) {
      const int sigBarH = (i + 1) * 3;
      const int barWidth  = 4;
      const int barX      = wifiX + i * 6;

      if (wifiStrength > i * 25) {
        tft.fillRoundRect(barX, wifiY - sigBarH, barWidth, sigBarH, 1, GREEN);
      } else {
        tft.drawRoundRect(barX, wifiY - sigBarH, barWidth, sigBarH, 1, UI_DIM_TEXT);
      }
    }

    tft.drawBitmap(bleIconX + 25, iconY, bitmap_icon_ble, 16, 16, bleColor);
    // Mark 1.32 neon header counts (left side was empty, icons unreadable)
    tft.setTextFont(1); tft.setTextSize(1);
    tft.setTextColor(0x07FF, UI_BG); tft.setCursor(7, y + 2); tft.print("WiFi ");
    tft.setTextColor(wifiDevices > 0 ? 0xFFE0 : UI_DIM_TEXT, UI_BG); tft.print(wifiDevices);
    tft.setTextColor(0x07FF, UI_BG); tft.setCursor(62, y + 2); tft.print("BLE ");
    tft.setTextColor(bleDevices > 0 ? 0xFFE0 : UI_DIM_TEXT, UI_BG); tft.print(bleDevices);
    if (scanPhase >= 0) {
      tft.setTextColor(MortalUI::CYAN, UI_BG); tft.setCursor(104, y + 2);
      tft.print(scanPhase == 0 ? "SCAN" : scanPhase == 1 ? "SCAN." :
                scanPhase == 2 ? "SCAN.." : "SCAN...");
    }
    tft.setTextColor(bleColor, UI_BG);

    if (sdCardPresent) {
      tft.drawBitmap(sdIconX + 10, y - 2, bitmap_icon_sdcard, 16, 16, GREEN);
    } else {
      tft.drawBitmap(sdIconX + 10, y - 2, bitmap_icon_nullsdcard, 16, 16, UI_DIM_TEXT);
    }

    if (bottomSeparator) {
      tft.drawFastHLine(0, barHeight - 1, tft.width(), UI_LINE);
    }

    lastBatteryPercentage = batteryPercentage;
    lastWifiHalf          = wifiHalf;
    lastBleHalf           = bleHalf;
    lastTempBand          = tempBand;
    lastSdSnap            = sdSnap;
    lastWardGpsIcon       = wardGpsIcon;
    lastWardBlinkPhase    = wardGpsIcon ? wardBlinkPhase : 0u;
    lastScanPhase         = scanPhase;
  }
}

static void statusBarTask(void* ) {
  static int prevBattPct    = -1;
  static int prevWifiHalf   = -100000;
  static int prevBleHalf    = -100000;
  static int prevTempBand   = -100;
  static int prevSdSnap     = -1;
  static bool prevWardIcon  = false;
  static uint32_t prevWardPhase = 0;
  static int prevScanPhase = -1;

  for (;;) {
    updateSdCardStatus();
    const float v = readBatteryVoltage();
    currentBatteryVoltage = v;

    const int pct = constrain(::map((int)(v * 100.f), 300, 420, 0, 100), 0, 100);
    const int wifi  = WifiScan::getLastCount();
    const int ble   = BleScan::getLastCount();
    const int wifiH = wifi; // Mark 1.34 exact
    const int bleH  = ble;
    const int tBand = 0; // Mark 1.30 temp icon/polling removed
    const int sdSn  = sdCardPresent ? 1 : 0;
    const bool ward = GpsWardriver::statusBarGpsIconActive();
    const uint32_t wPh = ward ? (millis() / kStatusBarWardBlinkHalfMs) : 0u;
    const int scanPh = autoScanAnyRunning() ? (int)((millis() / 400u) % 4u) : -1;

    bool need = false;
    if (statusBarBatteryMeaningfulChange(pct, prevBattPct, false)) {
      need = true;
    }
    if (wifiH != prevWifiHalf || bleH != prevBleHalf) {
      need = true;
    }
    if (tBand != prevTempBand || sdSn != prevSdSnap) {
      need = true;
    }
    if (ward != prevWardIcon) {
      need = true;
    }
    if (ward && wPh != prevWardPhase) {
      need = true;
    }
    if (scanPh != prevScanPhase) need = true;

    if (need) {
      statusBarDirty = true;
      prevBattPct     = pct;
      prevWifiHalf    = wifiH;
      prevBleHalf     = bleH;
      prevTempBand    = tBand;
      prevSdSnap      = sdSn;
      prevWardIcon    = ward;
      prevWardPhase   = ward ? wPh : 0u;
      prevScanPhase   = scanPh;
    }

    vTaskDelay(pdMS_TO_TICKS(400));
  }
}

void startStatusBarTask() {
  if (statusBarTaskHandle != nullptr) return;
  xTaskCreatePinnedToCore(
    statusBarTask,
    "statusBar",
    3072,  // Mark 1.27: was 2048; task no longer mounts SD, keep headroom
    nullptr,
    1,
    &statusBarTaskHandle,
    0
  );
}

/* Mark 1.0.0 sequential Auto Scan: one radio job at a time.
 * WiFi scan -> BLE scan -> 15 s pause -> repeat. Replaces the
 * stacked grace/idle/alternation gates that made Auto Scan look
 * dead and let background BLE init fight a resident WiFi STA. */
static int s_autoPhase = 0; // 0 WiFi, 1 BLE
static uint32_t s_autoPauseUntilMs = 0;
bool autoScanWifiTurn() {
  if (!settings().autoWifiScan) return false;
  if ((int32_t)(millis() - s_autoPauseUntilMs) < 0) return false;
  return s_autoPhase == 0 || !settings().autoBleScan;
}
bool autoScanBleTurn() {
  if (!settings().autoBleScan) return false;
  if ((int32_t)(millis() - s_autoPauseUntilMs) < 0) return false;
  return s_autoPhase == 1 || !settings().autoWifiScan;
}
void autoScanWifiFinished() { s_autoPhase = 1; s_autoPauseUntilMs = millis() + 400; }
void autoScanBleFinished() { s_autoPhase = 0; s_autoPauseUntilMs = millis() + 15000; }
void autoScanRequestImmediate() {
  s_autoPhase = 0; s_autoPauseUntilMs = 0;
  WifiScan::requestImmediate();
  BleScan::requestImmediate();
}
bool autoScanAnyRunning() { return WifiScan::bgRunning() || BleScan::bgRunning(); }

void pauseBackgroundRadioTasks() {
  waitTouchLift(); // Mark 1.32 selecting tap must not leak into feature/warning
  // Mark 1.31: WiFi/BLE first (they own the radio a feature is about
  // to use), GPS wardriver last (its stop can take seconds on SD).
  WifiScan::stopBackgroundScan();
  BleScan::stopBackgroundScan();
  GpsWardriver::stopBackgroundIfRunning();
}

void updateStatusBar() {
  powerStableTick(); // Mark 1.33 raise CPU/lift caps inside features too
  wifiRadioErrorTick(); // reaudit 25 sticky radio-error repaint

  if (statusBarTaskHandle != nullptr) {
    if (statusBarDirty) {
      drawStatusBar(currentBatteryVoltage, false);
      statusBarDirty = false;
    }
    return;
  }

  const unsigned long currentMillis = millis();
  const bool wardOn = GpsWardriver::statusBarGpsIconActive();
  static uint32_t s_noTaskLastWardPhase = UINT32_MAX;
  const uint32_t wardPh =
      wardOn ? (currentMillis / kStatusBarWardBlinkHalfMs) : 0u;
  const bool wardBlinkTick =
      wardOn && (s_noTaskLastWardPhase == UINT32_MAX || wardPh != s_noTaskLastWardPhase);
  if (wardOn) {
    s_noTaskLastWardPhase = wardPh;
  } else {
    s_noTaskLastWardPhase = UINT32_MAX;
  }

  if (currentMillis - lastStatusBarUpdate > STATUS_BAR_UPDATE_INTERVAL || wardBlinkTick) {
    float batteryVoltage = readBatteryVoltage();
    updateSdCardStatus();
    currentBatteryVoltage = batteryVoltage;
    drawStatusBar(batteryVoltage, false);
    lastBatteryVoltage = batteryVoltage;
    lastStatusBarUpdate = currentMillis;
  }
}

#if HAS_PCF8574_BUTTONS
static uint8_t s_pcf8574Addr = 0;

uint8_t getPcf8574Address() {
  return s_pcf8574Addr;
}

bool initPcf8574Buttons() {
  // Prevent I2C bus hangs (no ACK / missing pull-ups) from tripping the task WDT
  // and rebooting right after the intro on classic ESP32.
  Wire.begin();
  Wire.setTimeOut(50);

  pcf.pinMode(BTN_UP, INPUT_PULLUP);
  pcf.pinMode(BTN_DOWN, INPUT_PULLUP);
  pcf.pinMode(BTN_LEFT, INPUT_PULLUP);
  pcf.pinMode(BTN_RIGHT, INPUT_PULLUP);
  pcf.pinMode(BTN_SELECT, INPUT_PULLUP);

#if PCF8574_AUTO_DETECT
  for (uint8_t addr = PCF8574_ADDR_MIN; addr <= PCF8574_ADDR_MAX; addr++) {
    yield();
    if (pcf.begin(addr)) {
      s_pcf8574Addr = addr;
      Serial.printf("[PCF8574] auto-detected at 0x%02X\n", addr);
      break;
    }
  }
  if (s_pcf8574Addr == 0) {
    Serial.println("[PCF8574] not found (scanned 0x20-0x27)");
    return false;
  }
#else
  if (!pcf.begin(PCF8574_I2C_ADDR)) {
    Serial.printf("[PCF8574] not found at fixed address 0x%02X\n", PCF8574_I2C_ADDR);
    return false;
  }
  s_pcf8574Addr = PCF8574_I2C_ADDR;
  Serial.printf("[PCF8574] using fixed address 0x%02X\n", s_pcf8574Addr);
#endif

  return true;
}
#else
uint8_t getPcf8574Address() {
  return 0;
}

bool initPcf8574Buttons() {
  return false;
}
#endif

#if TOUCH_SHARES_TFT_SPI && !defined(BOARD_NM_CYD_C5)
#if defined(CONFIG_IDF_TARGET_ESP32S3)
static SPIClass s_sdSpi(FSPI);
#elif defined(CONFIG_IDF_TARGET_ESP32)
static SPIClass s_sdSpi(VSPI);
#else
static SPIClass s_sdSpi(FSPI);
#endif
#endif
/* Mark 1.19: NM-CYD-C5 has NO second SPIClass. Bruce bus_HAL.cpp
 * acquireSPIBus(): same MOSI as display -> return &tft.getSPIinstance(),
 * "it already owns a hardware controller, reuse it instead of trying
 * to claim a second one on the same pins". Display, touch and SD all
 * share the one TFT SPI instance, exactly as Bruce. The old
 * s_sdSpi(FSPI) was a second object on the same FSPI host/pins whose
 * begin() reconfigured the peripheral under TFT_eSPI/touch. */

/** Tracks whether SD.begin() currently owns a live mount on the shared SPI bus. */
static volatile bool s_sdFsMounted = false;
bool sdFsMounted() { return s_sdFsMounted; }

/** GPIO CS that last mounted SD (-1 = unknown). Tried first to avoid long SD.begin on wrong CS. */
static int8_t s_sdLastGoodCs = -1;

/** Mark 1.25: failed mount retries throttled (card may be inserted
 *  after boot); never gave-up-forever. */
static bool s_sdMountGaveUp = false;
static uint32_t s_sdLastFailMs = 0;

void sdRetryMount() {
  s_sdMountGaveUp = false;
  s_sdLastFailMs = 0;
}

/** Deselect every other SPI slave that shares the SD bus so none holds MISO. */
static void sdRaiseCsPin(int pin) {
  if (pin < 0) {
    return;
  }
  pinMode(pin, OUTPUT);
  digitalWrite(pin, HIGH);
}

static void sdReleaseOtherChipSelects() {
#if defined(BOARD_NM_CYD_C5)
  sdRaiseCsPin(XPT2046_CS); // touch CS1: never float during SD mount
  sdRaiseCsPin(TFT_CS);     // display CS23
#endif
#if defined(BOARD_NM_CYD_C5)
  // Mark 1.31: GPIO9 is CC1101_CS/PN532_SS/CSN *and* PN532 SDA;
  // GPIO8 is CE *and* PN532 SCL. Driving them push-pull here fought
  // the I2C bus (RFID entry stick). Release only: pullup = deselected.
  pinMode(9, INPUT_PULLUP);
  // never drive GPIO8
#else
#if defined(CC1101_CS)
  sdRaiseCsPin(CC1101_CS);
#endif
#if defined(PN532_SS)
  sdRaiseCsPin(PN532_SS);
#endif
#if defined(CSN_PIN_1)
  sdRaiseCsPin(CSN_PIN_1);
#endif
#if defined(CSN_PIN_2)
  sdRaiseCsPin(CSN_PIN_2);
#endif
#if defined(CSN_PIN_3)
  sdRaiseCsPin(CSN_PIN_3);
#endif
#if defined(CE_PIN_3)
  pinMode(CE_PIN_3, OUTPUT);
  digitalWrite(CE_PIN_3, LOW);
#endif
#endif
}

void sdSpiInit() {
#if defined(SD_SCLK) && defined(SD_MISO) && defined(SD_MOSI) && defined(SD_CS)
#if defined(BOARD_NM_CYD_C5)
  // Bruce: never begin() the display bus; it is already running.
  sdReleaseOtherChipSelects();
#elif TOUCH_SHARES_TFT_SPI
  s_sdSpi.begin(SD_SCLK, SD_MISO, SD_MOSI, SD_CS);
#else
  // On ESP32-S3 (v2), RFID bitbang remaps these pins — reset before reclaim.
  // On classic ESP32 (v1), SD often shares SPI with TFT_eSPI; gpio_reset_pin
  // after tft.init() can WDT/reboot during boot SD mount.
#if BOARD_HAS_ESP32S3
  gpio_reset_pin((gpio_num_t)SD_SCLK);
  gpio_reset_pin((gpio_num_t)SD_MISO);
  gpio_reset_pin((gpio_num_t)SD_MOSI);
  gpio_reset_pin((gpio_num_t)SD_CS);
#endif
  SPI.begin(SD_SCLK, SD_MISO, SD_MOSI, SD_CS);
  SPI.setDataMode(SPI_MODE0);
  SPI.setBitOrder(MSBFIRST);
  SPI.setFrequency(4000000);
#endif
#endif
}

bool sdMountChipSelect(uint8_t cs) {
#if defined(BOARD_NM_CYD_C5)
  tft.endWrite();
  return SD.begin(cs, tft.getSPIinstance(), 4000000);
#elif TOUCH_SHARES_TFT_SPI
  return SD.begin(cs, s_sdSpi, 4000000);
#else
  return SD.begin(cs, SPI, 4000000);
#endif
}

void initSDCard() {

#ifdef SD_CD
  pinMode(SD_CD, INPUT_PULLUP);
#endif

#if !BOARD_HAS_ESP32S3 && !defined(BOARD_NM_CYD_C5)
  // Classic ESP32: raise CS only. Full SD.begin is deferred — boot mount was
  // rebooting right after the intro ("3 sd").
  // NM-CYD-C5 mounts at boot: SD CS10 is separate from module CS9.
#if defined(SD_CS)
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
#endif
  sdReleaseOtherChipSelects();
  // Block auto-mount from settingsLoad / status bar until an SD feature asks.
  s_sdMountGaveUp = true;
  updateSdCardStatus();
  return;
#else
  restoreSdAfterSharedSpi(); // single bounded SD.begin attempt (CS10)
#if defined(BOARD_NM_CYD_C5)
  if (!s_sdFsMounted) {
    // Mark 1.2: never retry SD mount during boot (settingsLoad/Ducky used to
    // re-enter SD.begin repeatedly on the shared SPI bus). Features can call
    // sdRetryMount() when the user actually opens an SD screen.
    s_sdMountGaveUp = true;
    Serial.println("[sd] boot mount failed - continuing without SD");
  }
#endif
  updateSdCardStatus();
#endif
}

static bool sdPinIsOkForSdMount(uint8_t pin) {
#if defined(SD_CS)
  if (pin == SD_CS) {
    return true;
  }
#endif
#if defined(SD_CS_PIN)
#if defined(CC1101_CS)
  if (SD_CS_PIN != CC1101_CS && pin == SD_CS_PIN) {
    return true;
  }
#else
  if (pin == SD_CS_PIN) {
    return true;
  }
#endif
#endif
  return false;
}

static void sdAddPinUnique(uint8_t* pins, int* nTry, uint8_t p) {
  if (!sdPinIsOkForSdMount(p)) {
    return;
  }
  for (int j = 0; j < *nTry; j++) {
    if (pins[j] == p) {
      return;
    }
  }
  if (*nTry < 3) {
    pins[(*nTry)++] = p;
  }
}

/** SPI must already be SD wiring. Returns true if SD.begin succeeded. */
static bool sdTryBeginOrder() {
  uint8_t tryPins[3];
  int nTry = 0;
  if (s_sdLastGoodCs >= 0) {
    sdAddPinUnique(tryPins, &nTry, (uint8_t)s_sdLastGoodCs);
  }
#if defined(SD_CS)
  sdAddPinUnique(tryPins, &nTry, SD_CS);
#endif
#if defined(SD_CS_PIN)
#if defined(CC1101_CS)
  if (SD_CS_PIN != CC1101_CS) {
    sdAddPinUnique(tryPins, &nTry, SD_CS_PIN);
  }
#else
  sdAddPinUnique(tryPins, &nTry, SD_CS_PIN);
#endif
#endif
  for (int i = 0; i < nTry; i++) {
    if (sdMountChipSelect(tryPins[i])) {
      s_sdLastGoodCs = (int8_t)tryPins[i];
      return true;
    }
  }
  s_sdLastGoodCs = -1;
  return false;
}

/** Soft remount: keep current SPI pinmux. Safe while CC1101/nRF24 still need the bus
 *  (same SCK/MISO/MOSI as SD on DIV V2). Only raises other chip-selects and remounts FatFS. */
static bool sdRemountSoft() {
  sdReleaseOtherChipSelects();

#if defined(SD_SCLK) && defined(SD_MISO) && defined(SD_MOSI) && defined(SD_CS)
#if defined(BOARD_NM_CYD_C5)
  // Bruce: never begin() the display bus; it is already running.
  sdReleaseOtherChipSelects();
#elif TOUCH_SHARES_TFT_SPI
  s_sdSpi.begin(SD_SCLK, SD_MISO, SD_MOSI, SD_CS);
#else
  // Do not SPI.end()/gpio_reset here — that tears down CC1101 after SubGHz Init.
  SPI.begin(SD_SCLK, SD_MISO, SD_MOSI, SD_CS);
  SPI.setDataMode(SPI_MODE0);
  SPI.setBitOrder(MSBFIRST);
#endif
#endif

  SD.end();
  s_sdFsMounted = false;
  delay(2);
  if (sdTryBeginOrder()) {
    s_sdFsMounted = true;
#if !TOUCH_SHARES_TFT_SPI
    // SD.begin() often leaves the bus at 16–40 MHz; CC1101 cannot use that.
    SPI.setFrequency(4000000);
#endif
    return true;
  }
  return false;
}

bool isSDCardAvailable(bool allowRemount) {
#ifdef SD_CD
  updateSdCardStatus();
  if (!sdCardPresent) {
    return false;
  }
#endif

  /* Mark 1.33: cached mount state only. The old cardType()+SD.end()
   * probe ran from draw paths and could unmount FatFS under open
   * files (wardriver log, file manager). Anything that steals the
   * SPI bus already clears s_sdFsMounted via reclaim/restore, so a
   * live flag here means the mount is ours. Remount (SD.end/begin)
   * happens only at safe points: entry/action callers pass
   * allowRemount=true (default); draw paths pass false. */
  if (s_sdFsMounted) {
    if (!allowRemount) return true; // draw path: cache only, no SPI
    /* Reaudit 28: validate the mount at safe (entry/action)
     * points, throttled. The flag was never invalidated, so a
     * removed/swapped card stayed "mounted" forever and every
     * open failed against a dead FatFS. Root open is the probe;
     * failure invalidates + falls through to remount below. */
    static uint32_t s_sdLastValidateMs = 0;
    const uint32_t nowMs = millis();
    if (nowMs - s_sdLastValidateMs < 2000u) return true;
    s_sdLastValidateMs = nowMs;
    File root = SD.open("/");
    const bool ok = root && root.isDirectory();
    if (root) root.close();
    if (ok) return true;
    Serial.println("[sd] mount validation failed, invalidating");
    s_sdFsMounted = false;
    SD.end();
    sdRetryMount();
  }
  if (!allowRemount) {
    return false;
  }
  if (s_sdMountGaveUp && (millis() - s_sdLastFailMs < 3000)) {
    return false; // throttled retry (entry points call sdRetryMount)
  }

  // Prefer a soft remount so SubGHz (CC1101 on the same SPI pins) stays alive.
  if (sdRemountSoft()) {
    s_sdMountGaveUp = false;
    return true;
  }

  // Soft failed — pins may still be in RFID bitbang / Scanner remapped state.
  // Only do the destructive reclaim when no radio feature owns the bus.
  if (!feature_active) {
    restoreSdAfterSharedSpi();
    if (!s_sdFsMounted) {
      s_sdMountGaveUp = true;
      s_sdLastFailMs = millis();
      Serial.println("[sd] mount failed - retry throttled 3s");
    }
    return s_sdFsMounted;
  }
  s_sdMountGaveUp = true;
  s_sdLastFailMs = millis();
  return false;
}

/* Mark 1.27: loop-task only (call from loop(), main menu). Retries a
 * mount every 15 s so a card inserted after boot still appears, but on
 * the 16 KB loop stack and serialized with TFT/touch SPI use. */
void sdBackgroundTick() {
#if defined(BOARD_NM_CYD_C5)
  /* Mark 1.28: was every 15s via isSDCardAvailable() = TWO SD.begin()
   * attempts (soft + full reclaim), each timing out ~1s+ with no card
   * inserted -> periodic multi-second menu freeze (the lag). Now: one
   * soft attempt, every 30s, only after 5s user idle. Late-insert
   * still mounts; SD features still do the full reclaim on entry. */
  static uint32_t s_lastRetryMs = 0;
  if (s_sdFsMounted || feature_active || in_sub_menu) return;
  if (GpsWardriver::statusBarGpsIconActive()) return; // reaudit 28: no remount under wardriver
  const uint32_t now = millis();
  if (now < 20000 || now - s_lastRetryMs < 30000) return;
  if (now - (uint32_t)last_interaction_time < 5000u) return;
  s_lastRetryMs = now;
  if (sdRemountSoft()) {
    s_sdFsMounted = true;
    Serial.println("[sd] late-insert mount OK");
    updateSdCardStatus();
    requestStatusBarRedraw();
  }
#endif
}

void holdSdInactiveOnSharedSpi() {
#if defined(SD_CS)
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
#endif
#if !TOUCH_SHARES_TFT_SPI
  SPI.setDataMode(SPI_MODE0);
  SPI.setBitOrder(MSBFIRST);
  SPI.setFrequency(4000000);
#endif
}

void reclaimSharedSpiBus() {
  // Reset pinmux after RFID bitbang / Scanner remaps, but do NOT SD.begin().
  // Mounting SD here is what broke SubGHz: SD.begin raises SPI clock and parks
  // the card on the same MISO line CC1101 needs.
  sdReleaseOtherChipSelects();
#if defined(SD_CS)
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
#endif
#if defined(CC1101_CS)
  pinMode(CC1101_CS, OUTPUT);
  digitalWrite(CC1101_CS, HIGH);
#endif
#if defined(PN532_SS)
  pinMode(PN532_SS, OUTPUT);
  digitalWrite(PN532_SS, HIGH);
#endif

  SD.end();
  s_sdFsMounted = false;

#if !TOUCH_SHARES_TFT_SPI
  SPI.end();
#if BOARD_HAS_ESP32S3
#if defined(SD_SCLK) && defined(SD_MISO) && defined(SD_MOSI)
  gpio_reset_pin((gpio_num_t)SD_SCLK);
  gpio_reset_pin((gpio_num_t)SD_MISO);
  gpio_reset_pin((gpio_num_t)SD_MOSI);
#endif
  // PN532 software-SPI may have bitbanged these (on DIV V2 MOSI/MISO are
  // swapped vs SD/CC1101). Reset them even when they overlap SD pins.
#if defined(PN532_SCK)
  gpio_reset_pin((gpio_num_t)PN532_SCK);
#endif
#if defined(PN532_MISO)
  gpio_reset_pin((gpio_num_t)PN532_MISO);
#endif
#if defined(PN532_MOSI)
  gpio_reset_pin((gpio_num_t)PN532_MOSI);
#endif
#if defined(PN532_SS)
  gpio_reset_pin((gpio_num_t)PN532_SS);
  pinMode(PN532_SS, OUTPUT);
  digitalWrite(PN532_SS, HIGH);
#endif
#if defined(SD_CS)
  gpio_reset_pin((gpio_num_t)SD_CS);
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
#endif
#if defined(CC1101_CS)
  gpio_reset_pin((gpio_num_t)CC1101_CS);
  pinMode(CC1101_CS, OUTPUT);
  digitalWrite(CC1101_CS, HIGH);
#endif
#endif // BOARD_HAS_ESP32S3
#if defined(SD_SCLK) && defined(SD_MISO) && defined(SD_MOSI) && defined(SD_CS)
#if defined(CC1101_SCK) && defined(CC1101_MISO) && defined(CC1101_MOSI) && defined(CC1101_CS)
  // Prefer CC1101 CS as SPI SS — same data pins as SD on DIV V2, but matches
  // what ELECHOUSE SpiStart() will bind on the next Init().
  SPI.begin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, CC1101_CS);
#else
  SPI.begin(SD_SCLK, SD_MISO, SD_MOSI, SD_CS);
#endif
  SPI.setDataMode(SPI_MODE0);
  SPI.setBitOrder(MSBFIRST);
  SPI.setFrequency(4000000);
#endif
#elif defined(BOARD_NM_CYD_C5)
  // Bruce: display/touch/SD share tft.getSPIinstance(); never re-begin it.
  sdReleaseOtherChipSelects();
#else
#if defined(SD_SCLK) && defined(SD_MISO) && defined(SD_MOSI) && defined(SD_CS)
  s_sdSpi.begin(SD_SCLK, SD_MISO, SD_MOSI, SD_CS);
#endif
#endif
  delay(2);
}

void restoreSdAfterSharedSpi() {
  // Full reclaim + remount for menu/SD features after leaving SPI radios.
  reclaimSharedSpiBus();
  delay(5);
  if (sdTryBeginOrder()) {
    s_sdFsMounted = true;
#if !TOUCH_SHARES_TFT_SPI
    SPI.setFrequency(4000000);
#endif
  }
  requestStatusBarRedraw();
}

static const unsigned char* const kLoadingFrames[] = {
  bitmap_icon_skull_loading_1,
  bitmap_icon_skull_loading_2,
  bitmap_icon_skull_loading_3,
  bitmap_icon_skull_loading_4,
  bitmap_icon_skull_loading_5,
  bitmap_icon_skull_loading_6,
  bitmap_icon_skull_loading_7,
  bitmap_icon_skull_loading_8,
  bitmap_icon_skull_loading_9,
  bitmap_icon_skull_loading_10
};
static constexpr int kLoadingFrameCount = 10;

void loadingFrame(int frame, uint16_t color) {
  const int16_t bitmapWidth = 100;
  const int16_t bitmapHeight = 120;
  const int16_t logoX = (tft.width() - bitmapWidth) / 2;
  const int16_t logoY = (tft.height() - bitmapHeight) / 2;
  const int i = ((frame % kLoadingFrameCount) + kLoadingFrameCount) % kLoadingFrameCount;
  tft.drawBitmap(logoX, logoY, kLoadingFrames[i], bitmapWidth, bitmapHeight, color, FEATURE_BG); // Mark 1.24 no flicker
}

void loading(int frameDelay, uint16_t color, int16_t x, int16_t y, int repeats, bool center, bool scanSound) {
  if (scanSound) soundPlay(SoundFx::ScanStart); // Mark 1.26 scan skull sweep
  int16_t bitmapWidth = 100;
  int16_t bitmapHeight = 120;
  int16_t logoX = x;
  int16_t logoY = y;

  if (center) {
    int16_t screenWidth = tft.width();
    int16_t screenHeight = tft.height();
    logoX = (screenWidth - bitmapWidth) / 2;
    logoY = (screenHeight - bitmapHeight) / 2;
  }

  // Mark 1.30: deadline-based frames (draw time no longer stretches
  // the animation past the synced boot sound).
  const uint32_t t0 = millis();
  int frameIndex = 0;
  for (int r = 0; r < repeats; r++) {
    for (int i = 0; i < kLoadingFrameCount; i++, frameIndex++) {
      tft.drawBitmap(logoX, logoY, kLoadingFrames[i], bitmapWidth, bitmapHeight, color, FEATURE_BG);
      const uint32_t due = t0 + (uint32_t)(frameIndex + 1) * (uint32_t)frameDelay;
      const int32_t wait = (int32_t)(due - millis());
      if (wait > 0) delay((uint32_t)wait);
    }
  }
}

void displayLogo(uint16_t color, int displayTime) {
  int16_t bitmapWidth = 150;
  int16_t bitmapHeight = 150;
  int16_t screenWidth = tft.width();
  int16_t screenHeight = tft.height();
  int16_t logoX = (screenWidth - bitmapWidth) / 2;
  int16_t logoY = (screenHeight - bitmapHeight) / 2 - 20;

  tft.fillRect(logoX, logoY, bitmapWidth, bitmapHeight, FEATURE_BG);
  tft.drawBitmap(logoX, logoY, bitmap_icon_cifer, bitmapWidth, bitmapHeight, color);

  tft.setTextColor(color);
  tft.setTextFont(1);

  tft.setTextSize(2);
  int16_t textX = screenWidth / 3.5;
  int16_t textY = logoY + bitmapHeight + 10;
  tft.setCursor(textX, textY);
  tftPrintObf(OBF_PN, sizeof(OBF_PN));

  tft.setTextSize(1);
  textX = screenWidth / 3.5;
  textY += 20;
  tft.setCursor(textX, textY);
  tft.print("by ");
  tftPrintObf(OBF_DN, sizeof(OBF_DN));

  textX = screenWidth / 2.5;
  textY += 50;
  tft.setCursor(textX, textY);
  // Version is intentionally NOT obfuscated.
  tft.print(MORTALDIV_VERSION);

  Serial.println("==================================");
  serialPrintObf(OBF_PN, sizeof(OBF_PN), true);
  Serial.print("Developed by: "); serialPrintObf(OBF_DN, sizeof(OBF_DN), true);
  // Version is intentionally NOT obfuscated.
  Serial.print("Version:      "); Serial.println(MORTALDIV_VERSION);
  Serial.print("Contact:      "); serialPrintObf(OBF_EM, sizeof(OBF_EM), true);
  Serial.print("GitHub:       "); serialPrintObf(OBF_GH, sizeof(OBF_GH), true);
  Serial.print("Website:      "); serialPrintObf(OBF_WB, sizeof(OBF_WB), true);
  Serial.println("==================================");

  delay(displayTime);
}

/* Reaudit 29: SD-FM/Terminal repurpose nav slots (centre =
 * Refresh/Delete/Pause, left = Exit/Back), so the central nav
 * click (centre=Back, others=Move) was wrong/misleading there.
 * Local edge latch + the correct effect per action. All slots
 * are polled every call so held state never goes stale. */
static bool navClickEdge(int pin, bool& held, SoundFx fx) {
  const bool down = isTouchNavButtonPressed(pin);
  const bool edge = down && !held;
  held = down;
  if (edge) soundPlay(fx);
  return edge;
}

namespace Terminal {
// Mark 1.30 audit: Serial Monitor read USB-CDC console (baud cycling
// meaningless, competed with firmware logs). Now external UART1 on
// RX_PIN/TX_PIN (12/11); USB Serial left untouched for logs.
static HardwareSerial extSerial(1);
static void extSerialBegin(long baud) {
  extSerial.end();
  extSerial.setRxBufferSize(2048);
  extSerial.begin(baud, SERIAL_8N1, RX_PIN, TX_PIN);
}

#define TEXT_HEIGHT 16
#define BOT_FIXED_AREA 0
#define TOP_FIXED_AREA 86
#define DISPLAY_WIDTH 240
#define DISPLAY_HEIGHT 320
#define SCREEN_WIDTH 240
#define SCREENHEIGHT 320

static bool uiDrawn = false;

uint16_t yStart = TOP_FIXED_AREA;
uint16_t yArea = DISPLAY_HEIGHT - TOP_FIXED_AREA - BOT_FIXED_AREA;
uint16_t yDraw = DISPLAY_HEIGHT - BOT_FIXED_AREA - TEXT_HEIGHT;

uint16_t xPos = 0;

byte data = 0;

boolean change_colour = 1;
boolean selected = 1;
boolean terminalActive = true;

int blank[19];

long baudRates[] = {9600, 19200, 38400, 57600, 115200};
byte baudIndex = 4; // Mark 1.30 default 115200 (was 9600)

static int terminalContentBottom() {
  return featureHasTouchNavBar() ? (int)touchNavContentBottomY() : DISPLAY_HEIGHT;
}

static int terminalBotFixedArea() {
  const int bottom = terminalContentBottom();
  return (bottom < DISPLAY_HEIGHT) ? (DISPLAY_HEIGHT - bottom) : BOT_FIXED_AREA;
}

void setupScrollArea(uint16_t tfa, uint16_t bfa);
void scrollAddress(uint16_t vsp);
static void terminalResetScroll() {
  extSerial.end(); // Mark 1.30 external UART off on exit
  // Mark 1.21: hardware scroll area was never reset on exit, leaving
  // the whole UI shifted/frozen-looking after Serial Terminal.
  scrollAddress(0);
  setupScrollArea(0, 0);
}
static void terminalUpdateNavLabels() {
  if (!featureHasTouchNavBar()) {
    return;
  }
  setTouchNavLabels("Exit", nullptr, terminalActive ? "Pause" : "Active", nullptr, "Baud");
  redrawTouchButtonBar();
}

static void terminalCycleBaud() {
  if (terminalActive) {
    terminalActive = false;
    terminalUpdateNavLabels();
    return;
  }
  baudIndex = (baudIndex + 1) % 5;
  extSerialBegin(baudRates[baudIndex]); // Mark 1.30
  tft.fillRect(0, 37, DISPLAY_WIDTH, 16, ORANGE);
  tft.setTextColor(TFT_BLACK, ORANGE); // Mark 1.25 was white-on-white
  String baudMsg = " Serial RX12/TX11 " + String(baudRates[baudIndex]) + " baud ";
  tft.drawCentreString(baudMsg, DISPLAY_WIDTH / 2, 37, 2);
  delay(10);
}

static void terminalSetActive(bool active) {
  terminalActive = active;
  if (active) { while (extSerial.available()) extSerial.read(); } // Mark 1.0.0 no stale dump
  delay(10);
  tft.fillRect(0, 37, DISPLAY_WIDTH, 16, ORANGE);
  tft.setTextColor(TFT_BLACK, ORANGE); // Mark 1.25 was white-on-white
  if (active) {
    tft.drawCentreString(" Serial Terminal Active ", DISPLAY_WIDTH / 2, 37, 2);
  } else {
    String baudMsg = " Serial RX12/TX11 " + String(baudRates[baudIndex]) + " baud ";
    tft.drawCentreString(baudMsg, DISPLAY_WIDTH / 2, 37, 2);
  }
  terminalUpdateNavLabels();
}

static bool s_termNavHeld[3] = {false, false, false};
static void terminalHandleNavButtons() {
  if (!featureHasTouchNavBar()) {
    return;
  }
  const bool eLeft = navClickEdge(BTN_LEFT, s_termNavHeld[0], SoundFx::Back);
  const bool eRight = navClickEdge(BTN_RIGHT, s_termNavHeld[1], SoundFx::Select);
  const bool eSel = navClickEdge(BTN_SELECT, s_termNavHeld[2],
                                 terminalActive ? SoundFx::ToggleOff : SoundFx::ToggleOn);
  if (eLeft) {
    terminalResetScroll();
    feature_exit_requested = true;
    return;
  }
  if (eRight) {
    terminalCycleBaud();
    return;
  }
  if (eSel) {
    terminalSetActive(!terminalActive);
  }
}

void runUI() {

    #define STATUS_BAR_Y_OFFSET 20
    #define STATUS_BAR_HEIGHT 16
    #define ICON_SIZE 16
    #define ICON_NUM 3

    static int iconX[ICON_NUM] = {210, 170, 10};
    static int iconY = STATUS_BAR_Y_OFFSET;

    static const unsigned char* icons[ICON_NUM] = {
        bitmap_icon_sort_up_plus,
        bitmap_icon_power,
        bitmap_icon_go_back
    };

    if (!uiDrawn) {
        tft.drawLine(0, 19, 240, 19, UI_LINE);
        tft.fillRect(0, STATUS_BAR_Y_OFFSET, SCREEN_WIDTH, STATUS_BAR_HEIGHT, DARK_GRAY);

        for (int i = 0; i < ICON_NUM; i++) {
            if (icons[i] != NULL) {
                tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, UI_ICON);
            }
        }
        tft.drawLine(0, STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT, SCREEN_WIDTH, STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT, ORANGE);
        uiDrawn = true;
    }

    static unsigned long lastAnimationTime = 0;
    static int animationState = 0;
    static int activeIcon = -1;

    if (animationState > 0 && millis() - lastAnimationTime >= 150) {
        if (animationState == 1) {
            tft.drawBitmap(iconX[activeIcon], iconY, icons[activeIcon], ICON_SIZE, ICON_SIZE, UI_ICON);
            animationState = 2;

            switch (activeIcon) {
                case 0:
                  if (terminalActive) {
                    terminalActive = false;
                  } else if (!terminalActive) {
                    baudIndex = (baudIndex + 1) % 5;
                    extSerialBegin(baudRates[baudIndex]);
                    tft.fillRect(0, 37, DISPLAY_WIDTH, 16, ORANGE);
                    tft.setTextColor(TFT_BLACK, ORANGE); // Mark 1.25 was white-on-white
                    String baudMsg = " Serial RX12/TX11 " + String(baudRates[baudIndex]) + " baud ";
                    tft.drawCentreString(baudMsg, DISPLAY_WIDTH / 2, 37, 2);
                    delay(10);
                  }
                    break;
                case 1:
                    delay(10);
                    tft.fillRect(0, 37, DISPLAY_WIDTH, 16, ORANGE);
                    tft.setTextColor(TFT_BLACK, ORANGE); // Mark 1.25 was white-on-white
                    tft.drawCentreString(" Serial Terminal Active ", DISPLAY_WIDTH / 2, 37, 2);
                    terminalActive = true;
                    break;

                case 2:
                    terminalResetScroll();
                    feature_exit_requested = true;
                    break;
            }
        } else if (animationState == 2) {
            animationState = 0;
            activeIcon = -1;
        }
        lastAnimationTime = millis();
    }

    static unsigned long lastTouchCheck = 0;
    const unsigned long touchCheckInterval = 50;

    if (millis() - lastTouchCheck >= touchCheckInterval) {
        int x, y;
        if (feature_active && readTouchXY(x, y)) { // Mark 1.21: top icons incl. back always live
            if (y > STATUS_BAR_Y_OFFSET && y < STATUS_BAR_Y_OFFSET + STATUS_BAR_HEIGHT) {
                for (int i = 0; i < ICON_NUM; i++) {
                    if (x > iconX[i] && x < iconX[i] + ICON_SIZE) {
                        if (icons[i] != NULL && animationState == 0) {
                            soundPlay(i == 2 ? SoundFx::Back : SoundFx::Select); // Mark 1.33 Terminal icons were silent
                            tft.drawBitmap(iconX[i], iconY, icons[i], ICON_SIZE, ICON_SIZE, TFT_BLACK);
                            animationState = 1;
                            activeIcon = i;
                            lastAnimationTime = millis();
                        }
                        break;
                    }
                }
            }
        }
        lastTouchCheck = millis();
    }
}

void scrollAddress(uint16_t vsp) {
  tft.writecommand(0x37); // VSCRSADD (ILI9341/ST7789 same opcode)
  tft.writedata(vsp >> 8);
  tft.writedata(vsp);
}

int scroll_line() {
  int yTemp = yStart;
  tft.fillRect(0, yStart, blank[(yStart - TOP_FIXED_AREA) / TEXT_HEIGHT], TEXT_HEIGHT, TFT_BLACK);

  yStart += TEXT_HEIGHT;
  const int scrollLimit = DISPLAY_HEIGHT - terminalBotFixedArea();
  if (yStart >= scrollLimit) {
    yStart = TOP_FIXED_AREA + (yStart - scrollLimit);
  }
  scrollAddress(yStart);
  delay(1);
  return yTemp;
}

void setupScrollArea(uint16_t tfa, uint16_t bfa) {
  tft.writecommand(0x33); // VSCRDEF (ILI9341/ST7789 same opcode)
  tft.writedata(tfa >> 8);
  tft.writedata(tfa);
  tft.writedata((DISPLAY_HEIGHT - tfa - bfa) >> 8);
  tft.writedata(DISPLAY_HEIGHT - tfa - bfa);
  tft.writedata(bfa >> 8);
  tft.writedata(bfa);
}

void terminalSetup() {
  s_termNavHeld[0] = isTouchNavButtonPressed(BTN_LEFT); // reaudit 29 no entry-tap leak
  s_termNavHeld[1] = isTouchNavButtonPressed(BTN_RIGHT);
  s_termNavHeld[2] = isTouchNavButtonPressed(BTN_SELECT);
  setupTouchscreen();
  // Mark 1.34: reset hardware scroll + state BEFORE drawing anything.
  // Stale VSP/scroll area from a previous Terminal session shifted the
  // bottom nav bar on entry (icon appeared doubled/glitched).
  scrollAddress(0);
  setupScrollArea(0, 0);
  yStart = TOP_FIXED_AREA;
  xPos = 0;
  uiDrawn = false;
  tft.fillScreen(FEATURE_BG);

  tft.fillRect(0, 37, DISPLAY_WIDTH, 16, ORANGE);
  tft.setTextColor(TFT_BLACK, ORANGE); // Mark 1.25 was white-on-white
  String baudMsg = " Serial RX12/TX11 " + String(baudRates[baudIndex]) + " baud ";
  tft.drawCentreString(baudMsg, DISPLAY_WIDTH / 2, 37, 2);

  float currentBatteryVoltage = readBatteryVoltage();

  drawStatusBar(currentBatteryVoltage, true);

  uiDrawn = false;

  extSerialBegin(baudRates[baudIndex]); // Mark 1.30 external UART

  const int bfa = terminalBotFixedArea();
  yArea = DISPLAY_HEIGHT - TOP_FIXED_AREA - bfa;
  yDraw = DISPLAY_HEIGHT - bfa - TEXT_HEIGHT;
  setupScrollArea(TOP_FIXED_AREA, bfa);

  for (byte i = 0; i < 19; i++) blank[i] = 0;

  // Mark 1.34: clear bottom bar zone first so no stale icon survives,
  // then draw nav exactly once (bottom fixed area, outside scroll).
  if (featureHasTouchNavBar()) {
    tft.fillRect(0, terminalContentBottom(), DISPLAY_WIDTH,
                 DISPLAY_HEIGHT - terminalContentBottom(), FEATURE_BG);
  }
  terminalUpdateNavLabels();
}

void terminalLoop() {

  updateStatusBar();
  if (featureHasTouchNavBar()) {
    maintainTouchNavBar();
  }
  terminalHandleNavButtons();
  runUI();

  if (terminalActive) {
    // Mark 1.30: was 10 chars/loop + delay(10) = ~1000 char/s max,
    // garbling/lagging at 115200; and only CR made a newline (LF-only
    // senders ran off one line). Drain up to 256 chars, LF = newline.
    int charCount = 0;
    while (extSerial.available() && charCount < 256) {
      data = extSerial.read();
      if (data == '\r') { charCount++; continue; }
      if (data == '\n' || xPos > 231) {
        xPos = 0;
        yDraw = scroll_line();
        if (data == '\n') { charCount++; continue; }
      }
      if (data > 31 && data < 128) {
        xPos += tft.drawChar(data, xPos, yDraw, 2);
        blank[(18 + (yStart - TOP_FIXED_AREA) / TEXT_HEIGHT) % 19] = xPos;
      }
      charCount++;
    }
    if (charCount > 0) return; // keep draining, no idle delay
  }
  delay(5);
}

void terminalExit() { terminalResetScroll(); } // Mark 1.30

} // namespace Terminal

namespace AppSettingsUI {

static const int SCREEN_W = 240;
static const int BAR_H    = 22;
static const int TITLE_Y  = BAR_H + 4;
static const int TITLE_H  = 16;
static const int ROW_H    = 27;
static const int GAP_Y    = 2;
static const int PAD_X    = 12;
static const int LABEL_W  = 92;
static const int RADIUS   = 8;

static inline int rowY(int i) { return 62 + i * (ROW_H + GAP_Y); }

struct Rect { int x,y,w,h; };
static inline Rect makeRect(int x,int y,int w,int h){ return {x,y,w,h}; }
static inline void fillRound(const Rect& r, uint16_t c){ tft.fillRoundRect(r.x,r.y,r.w,r.h,RADIUS,c); }
static inline void drawRound(const Rect& r, uint16_t c){ tft.drawRoundRect(r.x,r.y,r.w,r.h,RADIUS,c); }

static uint16_t cardBG, cardEdge, textDim, textStrong, accentSoft, btnBg, btnFg, btnStroke;

static uint16_t blend565(uint16_t a, uint16_t b, uint8_t k ) {
  uint32_t rb = (((a & 0xF81F) * (255-k)) + ((b & 0xF81F) * k)) >> 8;
  uint32_t g  = (((a & 0x07E0) * (255-k)) + ((b & 0x07E0) * k)) >> 8;
  return (rb & 0xF81F) | (g & 0x07E0);
}
static void buildPalette() {

  cardBG     = UI_FG;
  cardEdge   = UI_LINE;
  textDim    = UI_TEXT;
  textStrong = UI_TEXT;
  accentSoft = UI_ICON;

  btnBg      = UI_BG;
  btnFg      = UI_FG;
  btnStroke  = UI_LINE;
}

static int  sel = 0;
static bool dirtySettings = false;
static bool uiDirty = false;

static const char* items[] = {"Brightness", "NeoPixel", "Auto Scan", "Speaker", "Volume", "HAT Switches", "SD Backup"};
static const int N = sizeof(items)/sizeof(items[0]);

static uint8_t  last_brightness;
static uint8_t  last_accent;
static bool     last_neopixel;
static uint8_t  last_neoBright; // Mark 1.22
static bool     last_autoScan;
static bool     last_speaker;
static uint8_t  last_volume;
static int      last_sel;

static bool dragging = false;

static uint32_t lastChangeMs = 0;

static Rect rowRect(int i) { return makeRect(PAD_X, rowY(i), SCREEN_W - PAD_X*2, ROW_H); }

static void setTitleFont() { tft.setTextFont(2); }
static void setLabelFont() { tft.setTextFont(2); }

static void drawTitle() { MortalUI::header("SETTINGS","MORTAL DIV // SYSTEM"); }

static void drawCardStatic(int i, bool selected) {
  Rect r = rowRect(i);

  MortalUI::gridBg(r.y, r.y + r.h);
  MortalUI::panel(r.x - 4, r.y, r.w + 8, r.h, selected);
  setLabelFont();
  tft.setTextColor(selected ? GREEN : textDim, MortalUI::PANEL);
  int ty = r.y + (r.h/2 - 6);
  tft.setCursor(r.x + 4, ty);
  tft.print(items[i]);
}

static void wipeBrightnessWidgetArea() {
  Rect r = rowRect(0);
  tft.fillRect(r.x + LABEL_W, r.y + 2, r.w - LABEL_W - 6, r.h - 4, MortalUI::PANEL);
}
static void wipeAccentWidgetArea() {
  Rect r = rowRect(1);
  tft.fillRect(r.x + LABEL_W, r.y + 2, r.w - LABEL_W - 6, r.h - 4, MortalUI::PANEL);
}
static void wipeSwitchWidgetArea(int row) {
  Rect r = rowRect(row);
  tft.fillRect(r.x + LABEL_W, r.y + 2, r.w - LABEL_W - 6, r.h - 4, MortalUI::PANEL);
}

static Rect rBrightTrack(){
  Rect r = rowRect(0);
  int left  = r.x + LABEL_W + 6;
  int right = r.x + r.w - 44;
  int w     = max(70, right - left);
  return makeRect(left, r.y + (r.h/2 - 8), w, 16);
}
static Rect rBrightKnob(uint8_t v) {
  Rect tr = rBrightTrack();
  int d = 18;
  int x = tr.x + (int)((uint32_t)v * (tr.w - d) / 255u);
  int y = tr.y + tr.h/2 - d/2;
  return makeRect(x, y, d, d);
}
static void drawBrightnessWidget(uint8_t v, bool selected) {
  tft.startWrite();
  wipeBrightnessWidgetArea();

  Rect tr = rBrightTrack();

  tft.fillRoundRect(tr.x, tr.y, tr.w, tr.h, tr.h/2, UI_BG);
  tft.drawRoundRect(tr.x, tr.y, tr.w, tr.h, tr.h/2, cardEdge);

  int fw = (int)((uint32_t)v * tr.w / 255u);
  tft.fillRoundRect(tr.x, tr.y, fw+2, tr.h, tr.h/2, UI_ICON);

  Rect kb = rBrightKnob(v);
  tft.fillCircle(kb.x + kb.w/2, kb.y + kb.h/2, kb.w/2, UI_FG);
  tft.drawCircle(kb.x + kb.w/2, kb.y + kb.h/2, kb.w/2, selected ? UI_ICON : UI_FG);

  int bx = tr.x + tr.w + 6, by = tr.y - 2, bw = 34, bh = tr.h + 4;
  tft.fillRoundRect(bx+1, by+1, bw, bh, 4, blend565(UI_BG, UI_FG, 28));
  tft.fillRoundRect(bx,   by,   bw, bh, 4, cardBG);
  tft.drawRoundRect(bx,   by,   bw, bh, 4, cardEdge);
  setLabelFont();
  tft.setTextColor(textStrong, cardBG);
  char buf[8]; snprintf(buf,sizeof(buf),"%3u", v);
  tft.setCursor(bx+5, by+2);
  tft.print(buf);

  tft.endWrite();
}
static void drawBrightness(uint8_t v, bool selected) {
  drawCardStatic(0, selected);
  drawBrightnessWidget(v, selected);
}

static Rect rVolumeTrack(){
  Rect r = rowRect(4);
  int left  = r.x + LABEL_W + 6;
  int right = r.x + r.w - 44;
  int w     = max(70, right - left);
  return makeRect(left, r.y + (r.h/2 - 8), w, 16);
}
static void drawVolumeWidget(uint8_t v, bool selected) {
  if (v > 100) v = 100;
  tft.startWrite();
  wipeSwitchWidgetArea(4);
  Rect tr = rVolumeTrack();
  tft.fillRoundRect(tr.x, tr.y, tr.w, tr.h, tr.h/2, UI_BG);
  tft.drawRoundRect(tr.x, tr.y, tr.w, tr.h, tr.h/2, cardEdge);
  int fw = (int)((uint32_t)v * tr.w / 100u);
  if (fw > 2) tft.fillRoundRect(tr.x, tr.y, fw, tr.h, tr.h/2, UI_ICON);
  int d = 18;
  int kx = tr.x + (int)((uint32_t)v * (tr.w - d) / 100u);
  tft.fillCircle(kx + d/2, tr.y + tr.h/2, d/2, UI_FG);
  tft.drawCircle(kx + d/2, tr.y + tr.h/2, d/2, selected ? UI_ICON : UI_FG);
  int bx = tr.x + tr.w + 6, by = tr.y - 2, bw = 34, bh = tr.h + 4;
  tft.fillRoundRect(bx, by, bw, bh, 4, cardBG);
  tft.drawRoundRect(bx, by, bw, bh, 4, cardEdge);
  setLabelFont();
  tft.setTextColor(textStrong, cardBG);
  char buf[8]; snprintf(buf,sizeof(buf),"%u%%", v);
  tft.setCursor(bx+3, by+2);
  tft.print(buf);
  tft.endWrite();
}
static void drawVolume(uint8_t v, bool selected) {
  drawCardStatic(4, selected);
  drawVolumeWidget(v, selected);
}
static Rect rAccentSwatch() {
  Rect r = rowRect(1);
  int sw = 18;
  int sx = r.x + r.w - sw - 6;
  int sy = r.y + (r.h - sw) / 2;
  return makeRect(sx, sy, sw, sw);
}
static void drawAccentWidget(uint8_t preset, bool ) {
  tft.startWrite();
  wipeAccentWidgetArea();

  Rect r = rowRect(1);
  int right = r.x + r.w - 6;
  int ty = r.y + (r.h / 2 - 6);

  setLabelFont();
  const char* name = accentPresetName(preset);
  int nameW = (int)tft.textWidth(name);
  Rect sw = rAccentSwatch();
  int nameX = sw.x - 8 - nameW;

  tft.setTextColor(textStrong, UI_BG);
  tft.setCursor(nameX, ty);
  tft.print(name);

  tft.fillRoundRect(sw.x, sw.y, sw.w, sw.h, 4, accentColor565(preset));
  tft.drawRoundRect(sw.x, sw.y, sw.w, sw.h, 4, cardEdge);

  tft.endWrite();
}
static void drawAccent(uint8_t preset, bool selected) {
  drawCardStatic(1, selected);
  drawAccentWidget(preset, selected);
}

static Rect rSwitchTrack(int row){
  Rect r = rowRect(row);
  const int w = 34;
  const int h = 14;
  int x = r.x + r.w - w - 10;
  int y = r.y + (r.h - h) / 2;
  return makeRect(x, y, w, h);
}
static Rect rSwitchKnob(bool on, int row) {
  Rect tr = rSwitchTrack(row);
  int d = tr.h - 4;
  int x = on ? (tr.x + tr.w - d - 2)
             : (tr.x + 2);
  int y = tr.y + (tr.h - d) / 2;
  return makeRect(x, y, d, d);
}
static void drawSwitchWidgetRow(bool on, bool , int row) {
  tft.startWrite();
  wipeSwitchWidgetArea(row);

  Rect tr = rSwitchTrack(row);

  tft.fillRoundRect(tr.x, tr.y, tr.w, tr.h, tr.h/2, UI_BG);
  tft.drawRoundRect(tr.x, tr.y, tr.w, tr.h, tr.h/2, cardEdge);

  if (on) {
    tft.fillRoundRect(tr.x+1, tr.y+1, tr.w-2, tr.h-2, tr.h/2, UI_ICON);
  }

  Rect kb = rSwitchKnob(on, row);
  uint16_t knobBody  = UI_FG;
  uint16_t knobEdge  = on ? UI.accent : UI_FG;
  tft.fillCircle(kb.x+kb.w/2, kb.y+kb.h/2, kb.w/2, knobBody);
  tft.drawCircle(kb.x+kb.w/2, kb.y+kb.h/2, kb.w/2, knobEdge);

  setLabelFont();
  tft.setTextColor(textStrong, MortalUI::PANEL);
  int labelX = tr.x - 26;
  int labelY = tr.y + 1;
  tft.setCursor(labelX, labelY);
  tft.print(on ? "ON" : "OFF");

  if (row == 1) {
    // NeoPixel brightness level left of the switch.
    char lvBuf[8];
    snprintf(lvBuf, sizeof(lvBuf), "%u", (unsigned)settings().neopixelBrightness);
    int lvW = (int)tft.textWidth(lvBuf);
    tft.setCursor(labelX - 8 - lvW, labelY);
    tft.print(lvBuf);
  }

  tft.endWrite();
}
static void drawSwitchRow(bool on, bool selected, int row) {
  drawCardStatic(row, selected);
  drawSwitchWidgetRow(on, selected, row);
}

static void drawNeoPixel(bool on, bool selected) { drawSwitchRow(on, selected, 1); }
static void drawAutoScan(bool on, bool selected) { drawSwitchRow(on, selected, 2); }
static void drawSpeaker(bool on, bool selected) { drawSwitchRow(on, selected, 3); }

static Rect backRect(){
  int h = tft.height();
  int bwTotal = SCREEN_W - PAD_X*2;
  int bh = 24;
  int bx = PAD_X;
  int by = h - bh - 8;
  const int gap = 8;
  int bw = (bwTotal - gap) / 2;
  return makeRect(bx, by, bw, bh);
}
static Rect saveRect(){
  Rect b = backRect();
  const int gap = 8;
  return makeRect(b.x + b.w + gap, b.y, b.w, b.h);
}
static void drawFooterButton(const Rect& b, const char* label, uint16_t body, uint16_t edge){

  FeatureUI::ButtonStyle style =
    (body == UI.accent) ? FeatureUI::ButtonStyle::Primary : FeatureUI::ButtonStyle::Secondary;
  FeatureUI::drawButtonRect(b.x, b.y, b.w, b.h, label, style);
}
static void footerToast(const char* msg, uint16_t color){
  Rect b = backRect();
  int y = b.y - 18;
  int h = 14;
  tft.fillRect(PAD_X, y, SCREEN_W - PAD_X*2, h, UI_BG);
  tft.setTextColor(color, UI_BG);
  tft.setTextFont(1);
  tft.setTextSize(1);
  tft.setCursor(PAD_X, y + 3);
  tft.print(msg);
}
static void drawFooter(bool backPressed=false, bool savePressed=false){
  Rect b = backRect();
  Rect s = saveRect();

  int clearX = PAD_X - 2;
  int clearW = SCREEN_W - (PAD_X*2) + 4;
  tft.fillRect(clearX, b.y-2, clearW, b.h+4, UI.bg);

  FeatureUI::drawButtonRect(b.x, b.y, b.w, b.h, "Back",
                            backPressed ? FeatureUI::ButtonStyle::Primary : FeatureUI::ButtonStyle::Secondary);

  FeatureUI::drawButtonRect(s.x, s.y, s.w, s.h, "Save",
                            FeatureUI::ButtonStyle::Primary);
}
static bool touchInRect(const Rect& r, int x, int y) {
  return (x>=r.x && x<=r.x+r.w && y>=r.y && y<=r.y+r.h);
}

static void drawAll() {
  MortalUI::gridBg();
  buildPalette();

  drawStatusBar(currentBatteryVoltage, true);
  setTitleFont();
  drawTitle();

  auto& s = settings();
  drawBrightness(s.brightness, sel==0);
  drawNeoPixel(s.neopixelEnabled, sel==1);
  bool autoScan = (s.autoWifiScan || s.autoBleScan);
  drawAutoScan(autoScan, sel==2);
  drawSpeaker(s.speakerEnabled, sel==3);
  drawVolume(s.volumePercent, sel==4);
  drawCardStatic(5, sel==5); // HAT switch map info row
  tft.setTextFont(2); tft.setTextColor(UI_ICON, UI_BG);
  tft.setCursor(SCREEN_W - PAD_X - 14, rowY(5) + 8); tft.print(">");
  drawCardStatic(6, sel==6); // SD export/import row
  tft.setTextFont(2); tft.setTextColor(UI_ICON, UI_BG);
  tft.setCursor(SCREEN_W - PAD_X - 14, rowY(6) + 8); tft.print(">");

  drawFooter(false, false);

  last_sel        = sel;
  last_brightness = s.brightness;
  last_accent     = s.accentColor;
  last_neopixel   = s.neopixelEnabled;
  last_neoBright  = s.neopixelBrightness; // Mark 1.22
  last_autoScan     = autoScan;
  last_speaker      = s.speakerEnabled;
  last_volume       = s.volumePercent;
  uiDirty = false;
}

static void redrawIfChanged() {
  auto& s = settings();

  if (sel != last_sel) {
    drawCardStatic(0, sel==0);  drawBrightnessWidget(s.brightness, sel==0);
    drawCardStatic(1, sel==1);  drawSwitchWidgetRow(s.neopixelEnabled, sel==1, 1);
    bool autoScan = (s.autoWifiScan || s.autoBleScan);
    drawCardStatic(2, sel==2);  drawSwitchWidgetRow(autoScan, sel==2, 2);
    drawCardStatic(3, sel==3);  drawSwitchWidgetRow(s.speakerEnabled, sel==3, 3);
    drawCardStatic(4, sel==4);  drawVolumeWidget(s.volumePercent, sel==4);
    drawCardStatic(5, sel==5);
    tft.setTextFont(2); tft.setTextColor(UI_ICON, UI_BG);
    tft.setCursor(SCREEN_W - PAD_X - 14, rowY(5) + 8); tft.print(">");
    drawCardStatic(6, sel==6);
    tft.setTextFont(2); tft.setTextColor(UI_ICON, UI_BG);
    tft.setCursor(SCREEN_W - PAD_X - 14, rowY(6) + 8); tft.print(">");
    last_sel = sel;
  } else {
    if (s.brightness != last_brightness) {
      drawBrightnessWidget(s.brightness, sel==0);
      last_brightness = s.brightness;
    }
    if (s.neopixelEnabled != last_neopixel ||
        s.neopixelBrightness != last_neoBright) {
      drawSwitchWidgetRow(s.neopixelEnabled, sel==1, 1);
      last_neopixel = s.neopixelEnabled;
      last_neoBright = s.neopixelBrightness; // Mark 1.22
    }
    bool autoScan = (s.autoWifiScan || s.autoBleScan);
    if (autoScan != last_autoScan) {
      drawSwitchWidgetRow(autoScan, sel==2, 2);
      last_autoScan = autoScan;
    }
    if (s.speakerEnabled != last_speaker) {
      drawSwitchWidgetRow(s.speakerEnabled, sel==3, 3);
      last_speaker = s.speakerEnabled;
    }
    if (s.volumePercent != last_volume) {
      drawVolumeWidget(s.volumePercent, sel==4);
      last_volume = s.volumePercent;
    }
  }

  uiDirty = false;
}

static bool applyBrightness(uint8_t v){
  if (v > 255) v = 255;
  auto& s = settings();
  if (s.brightness == v) return false;
  s.brightness = v;
  ::setBrightness(v);
  dirtySettings = true;
  uiDirty = true;
  lastChangeMs = millis();
  return true;
}
static bool applyAccent(uint8_t preset){
  auto& s = settings();
  preset = accentPresetClamp(preset);
  if (s.accentColor == preset) return false;
  s.accentColor = preset;
  soundPlay(SoundFx::Select); // Mark 1.31
  applyThemeToPalette(s.theme);
  // Mark 1.30: NeoPixel is solid green, accent does not change it
  buildPalette();
  dirtySettings = true;
  uiDirty = true;
  lastChangeMs = millis();
  return true;
}
static bool applyNeoPixel(bool en){
  auto& s = settings();
  // Mark 1.30: always re-send (a physically-stuck-on LED with flag off
  // was unrecoverable because OFF early-returned without sending).
  if (s.neopixelEnabled == en) { neoPixelApply(en, s.neopixelBrightness); return false; }
  s.neopixelEnabled = en;
  soundPlay(en ? SoundFx::ToggleOn : SoundFx::ToggleOff); // Mark 1.31
  neoPixelApply(en, s.neopixelBrightness); // Mark 1.21: actually drive LED
  dirtySettings = true;
  uiDirty = true;
  lastChangeMs = millis();
  return true;
}

static bool applySpeaker(bool en){
  auto& s = settings();
  if (s.speakerEnabled == en) return false;
  s.speakerEnabled = en;
  if (!en) soundStop(); else soundPlay(SoundFx::ToggleOn); // Mark 1.26
  dirtySettings = true; uiDirty = true; lastChangeMs = millis();
  return true;
}
static bool applyVolume(uint8_t v, bool preview){
  if (v > 100) v = 100;
  auto& s = settings();
  if (s.volumePercent == v) return false;
  s.volumePercent = v;
  dirtySettings = true; uiDirty = true; lastChangeMs = millis();
  if (preview && s.speakerEnabled && v > 0) soundPlay(SoundFx::Select);
  return true;
}
static bool applyAutoScan(bool en){
  auto& s = settings();
  if (s.autoWifiScan == en && s.autoBleScan == en) return false;
  s.autoWifiScan = en;
  s.autoBleScan  = en;
  if (en) autoScanRequestImmediate(); // scan now, not next interval
  soundPlay(en ? SoundFx::ToggleOn : SoundFx::ToggleOff); // Mark 1.31
  dirtySettings = true;
  uiDirty = true;
  lastChangeMs = millis();
  return true;
}

static void saveSettingsIfDirty() {
  // Mark 1.22: leaving Settings via Back auto-saves pending changes.
  if (dirtySettings && settingsSave()) dirtySettings = false;
}

// Mark 1.30: HAT switch map (Nabin 2026-12-22). Tap anywhere to return.
static void showHatSwitchInfo() {
  soundPlay(SoundFx::Select);
  MortalUI::gridBg();
  drawStatusBar(currentBatteryVoltage, true);
  MortalUI::header("HAT SWITCHES","SET SWITCH BEFORE FEATURE");
  static const char* lines[] = {
    "Switch 1 = IR",
    "Switch 2 = PN532 (RFID/NFC)",
    "Switch 3 = nRF24",
    "Switch 4 = CC1101 (SubGHz)",
    "Switch 5 = 433MHz RF module",
    "Switch 6 = Not connected",
  };
  tft.setTextFont(2);
  for (int i = 0; i < 6; i++) {
    const int y = 64 + i * 32;
    MortalUI::panel(8, y, 224, 26, i==0);
    tft.setTextColor(UI_TEXT, MortalUI::PANEL);
    tft.setCursor(PAD_X + 6, y + 5);
    tft.print(lines[i]);
  }
  tft.setTextFont(1); tft.setTextColor(UI_DIM_TEXT, UI_BG);
  tft.setCursor(PAD_X, 292); tft.print("Tap anywhere to go back");
  waitTouchLift();
  for (;;) {
    int tx, ty;
    if (readTouchXY(tx, ty)) break;
    if (isButtonPressed(BTN_SELECT)) break;
    delay(20);
  }
  waitTouchLift();
  soundPlay(SoundFx::Back);
  drawAll();
}
// Settings SD backup: export/import /config/settings-export.json.
// Import validates before applying (SettingsStore); on success the
// imported values are re-applied to hardware immediately.
static void showSdBackupPage() {
  soundPlay(SoundFx::Select);
  const char* status = "Export or import settings";
  uint16_t statusCol = UI_DIM_TEXT;
  for (;;) {
    MortalUI::gridBg();
    drawStatusBar(currentBatteryVoltage, true);
    MortalUI::header("SD BACKUP", "SETTINGS EXPORT / IMPORT");
    tft.setTextFont(1); tft.setTextColor(statusCol, UI_BG);
    tft.setCursor(PAD_X, 64); tft.print(status);
    tft.setTextColor(UI_DIM_TEXT, UI_BG);
    tft.setCursor(PAD_X, 78); tft.print("/config/settings-export.json");
    FeatureUI::drawButtonRect(8, 104, 224, 40, "EXPORT TO SD", FeatureUI::ButtonStyle::Primary);
    FeatureUI::drawButtonRect(8, 156, 224, 40, "IMPORT FROM SD", FeatureUI::ButtonStyle::Secondary);
    FeatureUI::drawButtonRect(8, 208, 224, 40, "BACK", FeatureUI::ButtonStyle::Secondary);
    waitTouchLift();
    bool acted = false;
    while (!acted) {
      if (isButtonPressed(BTN_SELECT)) { acted = true; status = nullptr; break; }
      int tx, ty;
      if (readTouchXY(tx, ty)) {
        if (tx >= 8 && tx < 232 && ty >= 104 && ty < 144) {
          saveSettingsIfDirty(); // export what is on screen, not stale file
          const bool ok = settingsExportToSd();
          status = ok ? "Exported OK" : "Export FAILED (SD?)";
          statusCol = ok ? UI.ok : UI.warn;
          soundPlay(ok ? SoundFx::Success : SoundFx::Error);
          acted = true;
        } else if (tx >= 8 && tx < 232 && ty >= 156 && ty < 196) {
          const bool ok = settingsImportFromSd();
          if (ok) {
            auto& s = settings();
            ::setBrightness(s.brightness);
            neoPixelApply(s.neopixelEnabled, s.neopixelBrightness);
            if (!s.speakerEnabled) soundStop();
            if (s.autoWifiScan || s.autoBleScan) autoScanRequestImmediate();
            dirtySettings = false; // import already saved primary+NVS
            status = "Imported + applied OK";
            statusCol = UI.ok;
            soundPlay(SoundFx::Success);
          } else {
            status = "Import FAILED (file/board?)";
            statusCol = UI.warn;
            soundPlay(SoundFx::Error);
          }
          acted = true;
        } else if (tx >= 8 && tx < 232 && ty >= 208 && ty < 248) {
          acted = true; status = nullptr;
        }
      }
      delay(20);
    }
    if (!status) break; // Back / SELECT
  }
  waitTouchLift();
  soundPlay(SoundFx::Back);
  drawAll();
}
static void handleTouch() {
  int tx, ty;
  static uint32_t lastToggleMs = 0;
  static bool accentArmed = true;
  static bool switchArmed = true; // Mark 1.21: one toggle per touch
  if (!readTouchXY(tx, ty)) {
    if (dragging) saveSettingsIfDirty(); // slider change saves persistently on release
    dragging = false;
    accentArmed = true;
    switchArmed = true;
    return;
  }

  Rect br = backRect();
  Rect sr = saveRect();
  if (touchInRect(br, tx, ty)) {
    soundPlay(SoundFx::Back); // Mark 1.31
    drawFooter(true, false);
    delay(25);
    drawFooter(false, false);
    saveSettingsIfDirty(); // Mark 1.22 auto-save on Back
    feature_exit_requested = true;
    return;
  }
  if (touchInRect(sr, tx, ty)) {
    soundPlay(SoundFx::Select); // Mark 1.31
    drawFooter(false, true);
    delay(25);
    drawFooter(false, false);
    if (dirtySettings) {
      bool ok = settingsSave();
      if (ok) {
        dirtySettings = false;
        soundPlay(SoundFx::Success);
        footerToast("Saved", UI.ok);
        delay(250);
        footerToast("      ", UI_BG);
      } else {
        soundPlay(SoundFx::Error);
        footerToast("Save FAILED", UI.warn);
      }
    } else {
      footerToast("No changes", UI_TEXT);
      delay(250);
      footerToast("         ", UI_BG);
    }
    return;
  }

  for (int i=0;i<N;++i){
    Rect rr = rowRect(i);
    if (ty >= rr.y && ty <= rr.y+rr.h) {
      if (sel != i && switchArmed) soundPlay(SoundFx::Move); // Mark 1.31 row click
      sel = i; break;
    }
  }
  if (sel == 5) { // HAT switch info (one open per touch)
    Rect rr = rowRect(5);
    if (ty >= rr.y && ty <= rr.y + rr.h && switchArmed) {
      switchArmed = false;
      showHatSwitchInfo();
    }
    return;
  }
  if (sel == 6) { // SD backup (one open per touch)
    Rect rr = rowRect(6);
    if (ty >= rr.y && ty <= rr.y + rr.h && switchArmed) {
      switchArmed = false;
      showSdBackupPage();
    }
    return;
  }

  auto& s = settings();

  if (sel == 0) {
    Rect tr = rBrightTrack();
    Rect kb = rBrightKnob(s.brightness);

    bool inTrack = (tx >= tr.x && tx <= tr.x+tr.w && ty >= tr.y-10 && ty <= tr.y+tr.h+10);
    bool inKnob  = (tx >= kb.x && tx <= kb.x+kb.w && ty >= kb.y && ty <= kb.y+kb.h);

    if (inTrack || inKnob) {
      dragging = true;
      long rel = tx - tr.x;
      if (rel < 0) rel = 0;
      if (rel > tr.w-1) rel = tr.w-1;
      uint8_t v = (uint8_t)((rel * 255L) / (tr.w - 1));
      applyBrightness(v);
    }
  } else if (sel == 1) {
    Rect tr = rSwitchTrack(1);
    // Mark 1.21: tap the NeoPixel label area to cycle LED brightness
    // 8 -> 16 -> 32 -> 48 -> 64 (switch itself toggles on/off).
    if (tx < tr.x - 10) {
      uint32_t now = millis();
      if (switchArmed && (now - lastToggleMs > 250)) {
        uint8_t lv = s.neopixelBrightness;
        lv = (lv < 16) ? 16 : (lv < 32) ? 32 : (lv < 48) ? 48 : (lv < 64) ? 64 : 8;
        s.neopixelBrightness = lv;
        if (s.neopixelEnabled) neoPixelApply(true, lv);
        dirtySettings = true; uiDirty = true; lastChangeMs = now;
        lastToggleMs = now; switchArmed = false;
      }
    }
    if (tx >= tr.x && tx <= tr.x+tr.w && ty >= tr.y-10 && ty <= tr.y+tr.h+10) {
      uint32_t now = millis();
      if (switchArmed && (now - lastToggleMs > 250)) {
        applyNeoPixel(!s.neopixelEnabled);
        lastToggleMs = now;
        switchArmed = false;
      }
    }
  } else if (sel == 4) {
    Rect tr = rVolumeTrack();
    if (tx >= tr.x - 6 && tx <= tr.x+tr.w+6 && ty >= tr.y-10 && ty <= tr.y+tr.h+10) {
      dragging = true;
      long rel = tx - tr.x;
      if (rel < 0) rel = 0;
      if (rel > tr.w-1) rel = tr.w-1;
      uint8_t v = (uint8_t)((rel * 100L) / (tr.w - 1));
      // preview beep at most every 250ms while dragging
      static uint32_t lastVolPreviewMs = 0;
      uint32_t now = millis();
      bool preview = (now - lastVolPreviewMs > 250);
      if (applyVolume(v, preview) && preview) lastVolPreviewMs = now;
    }
  } else if (sel == 2 || sel == 3) {
    Rect tr = rSwitchTrack(sel);
    if (tx >= tr.x && tx <= tr.x+tr.w && ty >= tr.y-10 && ty <= tr.y+tr.h+10) {
      uint32_t now = millis();
      if (switchArmed && (now - lastToggleMs > 250)) {
        if (sel == 3) applySpeaker(!s.speakerEnabled);
        else { bool autoScan = (s.autoWifiScan || s.autoBleScan); applyAutoScan(!autoScan); }
        lastToggleMs = now;
        switchArmed = false;
      }
    }
  }
}

void setup(){

  applyThemeToPalette(settings().theme);
  buildPalette();
  // Mark 1.33: re-assert through the capped setters, so opening
  // Settings inside the boot stable window cannot undo the
  // backlight/NeoPixel caps (full values apply at powerStableTick).
  neoPixelApply(settings().neopixelEnabled, settings().neopixelBrightness);
  ::setBrightness(settings().brightness);
  sel = 0; dirtySettings = false; uiDirty = false; dragging = false;
  drawAll();
}

void loop(){
  powerStableTick(); // reaudit 3: Settings loop lifts caps/CPU too
  bool changedByButtons=false;

  static bool upWasDown     = false;
  static bool downWasDown   = false;
  static bool leftWasDown   = false;
  static bool rightWasDown  = false;
  static bool selectWasDown = false;
  static uint32_t lastNavMs = 0;
  static uint32_t lastActionMs = 0;
  const uint32_t NAV_DEBOUNCE_MS    = 140;
  const uint32_t ACTION_DEBOUNCE_MS = 140;

  uint32_t now = millis();

  bool upNow     = isButtonPressed(BTN_UP);
  bool downNow   = isButtonPressed(BTN_DOWN);
  bool leftNow   = isButtonPressed(BTN_LEFT);
  bool rightNow  = isButtonPressed(BTN_RIGHT);
  bool selectNow = isButtonPressed(BTN_SELECT);

  if (selectNow && !selectWasDown && (now - lastActionMs > ACTION_DEBOUNCE_MS)) {
    soundPlay(SoundFx::Back); // Mark 1.31
    saveSettingsIfDirty(); // Mark 1.22 auto-save on Back/exit
    feature_exit_requested = true;
    lastActionMs = now;
    return;
  }

  if (upNow && !upWasDown && (now - lastNavMs > NAV_DEBOUNCE_MS)) {
    sel=(sel+N-1)%N; changedByButtons=true; soundPlay(SoundFx::Move);
    lastNavMs = now;
  }
  if (downNow && !downWasDown && (now - lastNavMs > NAV_DEBOUNCE_MS)) {
    sel=(sel+1)%N;   changedByButtons=true; soundPlay(SoundFx::Move);
    lastNavMs = now;
  }

  if (leftNow && !leftWasDown && (now - lastActionMs > ACTION_DEBOUNCE_MS)){
    auto& s=settings();
    if (sel==0 && s.brightness>0)      { applyBrightness(s.brightness>8? s.brightness-8:0); }
    else if (sel==1)                   { applyNeoPixel(false); }
    else if (sel==2)                   { applyAutoScan(false); }
    else if (sel==3)                   { applySpeaker(false); }
    else if (sel==4)                   { applyVolume(s.volumePercent>5? s.volumePercent-5:0, true); saveSettingsIfDirty(); }
    changedByButtons=true;
    lastActionMs = now;
  }
  if ((rightNow && !rightWasDown) && (now - lastActionMs > ACTION_DEBOUNCE_MS)){
    auto& s=settings();
    if (sel==0 && s.brightness<255)    { applyBrightness(s.brightness+8); }
    else if (sel==1)                   { applyNeoPixel(true); }
    else if (sel==2)                   { applyAutoScan(true); }
    else if (sel==3)                   { applySpeaker(true); }
    else if (sel==4)                   { applyVolume(s.volumePercent<95? s.volumePercent+5:100, true); saveSettingsIfDirty(); }
    else if (sel==5)                   { showHatSwitchInfo(); }
    else if (sel==6)                   { showSdBackupPage(); }
    changedByButtons=true;
    lastActionMs = now;
  }

  upWasDown     = upNow;
  downWasDown   = downNow;
  leftWasDown   = leftNow;
  rightWasDown  = rightNow;
  selectWasDown = selectNow;

  handleTouch();

  if (changedByButtons || uiDirty) redrawIfChanged();

  delay(5); // Mark 1.33 idle yield
}

}

// Advanced feature (Nabin request): live C5 system monitor.
namespace SystemMonitor {
static uint32_t s_last=0;
static const char* resetReasonText() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:  return "POWER ON";
    case ESP_RST_EXT:      return "EXT PIN";
    case ESP_RST_SW:       return "SOFTWARE";
    case ESP_RST_PANIC:    return "PANIC";
    case ESP_RST_INT_WDT:  return "INT WDT";
    case ESP_RST_TASK_WDT: return "TASK WDT";
    case ESP_RST_WDT:      return "WDT";
    case ESP_RST_DEEPSLEEP:return "DEEP SLEEP";
    case ESP_RST_BROWNOUT: return "BROWNOUT";
    case ESP_RST_SDIO:     return "SDIO";
    default:               return "UNKNOWN";
  }
}
static void draw(){
  MortalUI::gridBg(); MortalUI::header("SYSTEM MONITOR","NM-CYD-C5 // LIVE");
  char b[64]; int y=57;
  // Compact rows: 12 diagnostics fit 57..283, above the nav bar.
  auto row=[&](const char* k,const char* v,uint16_t c=GREEN){
    MortalUI::panel(8,y,224,17,false);
    tft.setTextFont(1); tft.setTextColor(UI_DIM_TEXT,MortalUI::PANEL); tft.setCursor(16,y+5); tft.print(k);
    tft.setTextFont(2); tft.setTextColor(c,MortalUI::PANEL);
    tft.setCursor(232-tft.textWidth(v),y+1); tft.print(v); y+=19; };
  row("FIRMWARE", MORTALDIV_VERSION, MortalUI::CYAN);
  snprintf(b,sizeof(b),"%u MHz",(unsigned)getCpuFrequencyMhz()); row("CPU",b);
  snprintf(b,sizeof(b),"%u KB",(unsigned)(ESP.getFreeHeap()/1024)); row("FREE HEAP",b);
  snprintf(b,sizeof(b),"%u KB",(unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)/1024)); row("LARGEST BLOCK",b);
  // Loop-task stack headroom (high-water mark, bytes -> KB).
  snprintf(b,sizeof(b),"%u KB",(unsigned)(uxTaskGetStackHighWaterMark(nullptr)/1024)); row("STACK FREE",b);
  snprintf(b,sizeof(b),"%u / %u MB",(unsigned)(ESP.getFreePsram()/(1024*1024)),
           (unsigned)(ESP.getPsramSize()/(1024*1024))); row("PSRAM FREE",b,MortalUI::CYAN);
  snprintf(b,sizeof(b),"%u MB",(unsigned)(ESP.getFlashChipSize()/(1024*1024))); row("FLASH",b,MortalUI::CYAN);
  snprintf(b,sizeof(b),"%.1f C",temperatureRead()); row("CHIP TEMP",b,MortalUI::YELLOW);
  row("LAST RESET",resetReasonText(),
      esp_reset_reason()==ESP_RST_BROWNOUT||esp_reset_reason()==ESP_RST_PANIC?RED:GREEN);
  uint32_t up=millis()/1000; snprintf(b,sizeof(b),"%02u:%02u:%02u",(unsigned)(up/3600),(unsigned)(up/60%60),(unsigned)(up%60)); row("UPTIME",b);
  row("SD CARD",isSDCardAvailable(false)?"READY":"NONE",isSDCardAvailable(false)?GREEN:RED);
  // Honest battery: NM-CYD-C5 has no battery ADC (BATTERY_ADC_PIN=-1),
  // so no percentage/voltage is invented; USB power is reported.
  if(currentBatteryVoltage>0.05f){snprintf(b,sizeof(b),"%.2f V",currentBatteryVoltage);row("BATTERY",b);}
  else row("BATTERY","USB / n/a",MortalUI::CYAN);
  drawStatusBar(currentBatteryVoltage,true);
}
void setup(){
  setTouchNavLabels(nullptr,nullptr,"Exit",nullptr,nullptr); s_last=0; draw();
  // One-line diagnostics snapshot for serial logs / bug reports.
  Serial.printf("[diag] %s reset=%s heap=%u largest=%u stackFree=%u psram=%u flash=%u sd=%d\n",
    MORTALDIV_VERSION, resetReasonText(), (unsigned)ESP.getFreeHeap(),
    (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
    (unsigned)uxTaskGetStackHighWaterMark(nullptr),
    (unsigned)ESP.getPsramSize(), (unsigned)ESP.getFlashChipSize(),
    isSDCardAvailable(false) ? 1 : 0);
}
void loop(){
  if(featureExitButtonPressed()){ feature_exit_requested=true; return; }
  if(millis()-s_last>1000){ s_last=millis(); draw(); }
  delay(20);
}
} // namespace SystemMonitor
namespace SdFileManager {

using FeatureUI::Button;
using FeatureUI::ButtonStyle;

static constexpr uint16_t COL_BG   = FEATURE_BG;
static constexpr int STATUS_BAR_H = 20;
static constexpr int HEADER_H = 54;

static String ellipsize(const String& s, int maxW, uint8_t font) {
  if (tft.textWidth(s, font) <= maxW) return s;
  String out = s;
  while (out.length() > 0 && tft.textWidth(out + "...", font) > maxW) {
    out.remove(out.length() - 1);
  }
  return out + "...";
}

struct Entry {
  String name;
  String path;
  bool isDir = false;
  uint32_t size = 0;
  bool isUp = false; // synthetic ".."
};

enum class Page : uint8_t { Browser, Info, ConfirmDelete };

static Page page = Page::Browser;
static std::vector<Entry> entries;
static bool entriesTruncated = false; // reaudit 52 cap 256
static String cwd = "/";
static int sel = 0;
static int listStart = 0;
static bool uiDirty = true;
static bool touchActive = false;
static bool touchDragging = false;
static int touchStartX = 0;
static int touchStartY = 0;
static int touchLastY = 0;
static int scrollAccumY = 0;

static Button browserBtns[4];
static Button infoBtns[2];
static Button confirmBtns[2];

static String lastErr;

static int sdFmContentBottom() {
  return featureHasTouchNavBar() ? (int)touchNavContentBottomY()
                                 : (int)(tft.height() - FeatureUI::FOOTER_H - 2);
}

static void sdFmRestoreNavChrome() {
  if (!featureHasTouchNavBar()) {
    return;
  }
  invalidateTouchButtonCue();
  maintainTouchNavBar();
}

static char s_sdFmNavCache[5][12] = {{0}};

static void sdFmResetNavLabelCache() {
  for (int i = 0; i < 5; ++i) {
    s_sdFmNavCache[i][0] = '\0';
  }
}

static void sdFmApplyNavLabels(const char* left, const char* down, const char* center,
                               const char* up, const char* right) {
  if (!featureHasTouchNavBar()) {
    return;
  }
  const char* src[5] = {left, down, center, up, right};
  bool same = true;
  for (int i = 0; i < 5; ++i) {
    const char* s = (src[i] && src[i][0]) ? src[i] : "";
    if (strcmp(s_sdFmNavCache[i], s) != 0) {
      same = false;
      break;
    }
  }
  if (same) {
    return;
  }
  for (int i = 0; i < 5; ++i) {
    const char* s = (src[i] && src[i][0]) ? src[i] : "";
    strncpy(s_sdFmNavCache[i], s, sizeof(s_sdFmNavCache[i]) - 1);
    s_sdFmNavCache[i][sizeof(s_sdFmNavCache[i]) - 1] = '\0';
  }
  setTouchNavLabels(left, down, center, up, right);
  redrawTouchButtonBar();
}

static void sdFmUpdateBrowserNavLabels() {
  sdFmApplyNavLabels("Exit", "Next", "Refresh", "Prev", "Open");
}

static void sdFmUpdateInfoNavLabels() {
  sdFmApplyNavLabels("Back", nullptr, "Delete", nullptr, nullptr);
}

static void sdFmUpdateConfirmNavLabels() {
  sdFmApplyNavLabels("Cancel", nullptr, "Delete", nullptr, nullptr);
}

static void clampSel();
static bool reloadDir(const String& path, String* errOut);
static void resetListDrawCache();
static void drawBrowserPage(bool full = true);
static void drawConfirmDeletePage();
static void openSelected();
static bool deleteSelected(String* errOut);

static bool s_sdFmNavHeld[5] = {false, false, false, false, false};
static void sdFmHandleNavButtons() {
  if (!featureHasTouchNavBar()) {
    return;
  }
  // Reaudit 29: correct click per action (centre is Refresh/
  // Delete here, not Back; left is Exit/Back/Cancel).
  const bool eLeft = navClickEdge(BTN_LEFT, s_sdFmNavHeld[0], SoundFx::Back);
  const bool eDown = navClickEdge(BTN_DOWN, s_sdFmNavHeld[1], SoundFx::Move);
  const bool eSel = navClickEdge(BTN_SELECT, s_sdFmNavHeld[2], SoundFx::Select);
  const bool eUp = navClickEdge(BTN_UP, s_sdFmNavHeld[3], SoundFx::Move);
  const bool eRight = navClickEdge(BTN_RIGHT, s_sdFmNavHeld[4], SoundFx::Select);
  if (page == Page::Browser) {
    if (eLeft) {
      feature_exit_requested = true;
      return;
    }
    if (eUp && !entries.empty()) {
      sel--;
      clampSel();
      drawBrowserPage(false);
      return;
    }
    if (eDown && !entries.empty()) {
      sel++;
      clampSel();
      drawBrowserPage(false);
      return;
    }
    if (eRight) {
      openSelected();
      return;
    }
    if (eSel) {
      reloadDir(cwd, nullptr);
      drawBrowserPage(true);
    }
  } else if (page == Page::Info) {
    if (eLeft) {
      drawBrowserPage();
      return;
    }
    if (eSel) {
      drawConfirmDeletePage();
    }
  } else if (page == Page::ConfirmDelete) {
    if (eLeft) {
      drawBrowserPage();
      return;
    }
    if (eSel) {
      String err;
      const bool ok = deleteSelected(&err);
      soundPlay(ok ? SoundFx::Success : SoundFx::Error);
      if (!ok) {
        showNotification("Delete", err.c_str());
        delay(500);
      }
      reloadDir(cwd, nullptr);
      drawBrowserPage();
    }
  }
}

static File sdOpenCompat(const String& path) {
  File f = SD.open(path.c_str());
  if (f) return f;
  if (path.length() > 1 && path[0] == '/') {
    f = SD.open(path.substring(1).c_str());
  }
  return f;
}

static bool sdRemoveCompat(const String& path) {
  if (SD.remove(path.c_str())) return true;
  if (path.length() > 1 && path[0] == '/') return SD.remove(path.substring(1).c_str());
  return false;
}

static bool sdRmdirCompat(const String& path) {
  if (SD.rmdir(path.c_str())) return true;
  if (path.length() > 1 && path[0] == '/') return SD.rmdir(path.substring(1).c_str());
  return false;
}

static String normalizePath(const String& path) {
  if (path.length() == 0) return "/";
  String p = path;
  if (p[0] != '/') p = "/" + p;

  String out;
  out.reserve(p.length());
  bool lastSlash = false;
  for (size_t i = 0; i < p.length(); ++i) {
    char c = p[i];
    if (c == '/') {
      if (!lastSlash) out += c;
      lastSlash = true;
    } else {
      out += c;
      lastSlash = false;
    }
  }

  while (out.length() > 1 && out.endsWith("/")) {
    out.remove(out.length() - 1);
  }
  return out;
}

static void clampSel() {
  if (entries.empty()) { sel = 0; return; }
  if (sel < 0) sel = 0;
  if (sel >= (int)entries.size()) sel = (int)entries.size() - 1;
}

static void listLayout(int& top, int& bottom, int& rowH, int& maxVisible) {
  top = STATUS_BAR_H + HEADER_H + 6;
  bottom = sdFmContentBottom();
  rowH = 22;
  maxVisible = max(1, (bottom - top) / rowH);
}

static void clampListStart(int maxVisible) {
  int maxStart = max(0, (int)entries.size() - maxVisible);
  if (listStart < 0) listStart = 0;
  if (listStart > maxStart) listStart = maxStart;
}

static void ensureSelectionVisible(int maxVisible) {
  if (entries.empty()) { listStart = 0; return; }
  if (sel < listStart) listStart = sel;
  if (sel >= listStart + maxVisible) listStart = sel - maxVisible + 1;
  clampListStart(maxVisible);
}

static String parentPath(const String& p) {
  String np = normalizePath(p);
  if (np == "/") return "/";
  int slash = np.lastIndexOf('/');
  if (slash <= 0) return "/";
  return np.substring(0, slash);
}

static bool reloadDir(const String& path, String* errOut = nullptr) {
  entries.clear();
  entriesTruncated = false;
  lastErr = "";

  if (!isSDCardAvailable()) {
    if (errOut) *errOut = "SD not mounted";
    lastErr = "SD not mounted";
    return false;
  }

  String openPath = normalizePath(path);

  File dir = sdOpenCompat(openPath);
  if (!dir) {
    if (errOut) *errOut = "Open dir failed";
    lastErr = "Open dir failed";
    return false;
  }
  if (!dir.isDirectory()) {
    dir.close();
    if (errOut) *errOut = "Not a directory";
    lastErr = "Not a directory";
    return false;
  }

  cwd = openPath;

  if (cwd != "/") {
    Entry up;
    up.name = "..";
    up.path = parentPath(cwd);
    up.isDir = true;
    up.isUp = true;
    entries.push_back(up);
  }

  for (;;) {
    if (entries.size() >= 256) { // reaudit 52: cap RAM/list load
      entriesTruncated = true;
      break;
    }
    File f = dir.openNextFile();
    if (!f) break;

    Entry e;
    {
      String raw = String(f.name());
      while (raw.endsWith("/")) raw.remove(raw.length() - 1);
      int slash = raw.lastIndexOf('/');
      String base = (slash >= 0) ? raw.substring(slash + 1) : raw;
      while (base.startsWith("/")) base.remove(0, 1);
      while (base.endsWith("/")) base.remove(base.length() - 1);
      e.name = base.length() ? base : raw;
      while (e.name.startsWith("/")) e.name.remove(0, 1);
      while (e.name.endsWith("/")) e.name.remove(e.name.length() - 1);
      if (e.name.length() == 0) { f.close(); continue; }
    }
    e.isDir = f.isDirectory();
    e.size = e.isDir ? 0 : (uint32_t)f.size();
    if (cwd == "/") e.path = "/" + e.name;
    else e.path = cwd + "/" + e.name;
    e.path = normalizePath(e.path);

    entries.push_back(e);
    f.close();
    yield();
  }
  dir.close();

  // Sort, keeping ".." first when present.
  int start = (entries.size() && entries[0].isUp) ? 1 : 0;
  std::sort(entries.begin() + start, entries.end(), [](const Entry& a, const Entry& b) {
    if (a.isDir != b.isDir) return a.isDir > b.isDir;
    return a.name < b.name;
  });

  sel = 0;
  listStart = 0;
  uiDirty = true;
  resetListDrawCache();
  return true;
}

static void drawHeader(const char* title) {
  const int w = tft.width();
  const int y0 = STATUS_BAR_H;
  MortalUI::gridBg(y0,y0+HEADER_H);
  MortalUI::glitchText(8,y0+4,title,2);

  tft.setTextFont(1);
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  String pathLine = ellipsize(cwd, w - 16, 1);
  tft.setCursor(8, y0 + 24);
  tft.print(pathLine);

  String right = entries.empty()
    ? String("0/0")
    : String(sel + 1) + "/" + String((int)entries.size());
  String left = String("Items: ") + String((int)entries.size()) +
                (entriesTruncated ? "+" : ""); // reaudit 52
  int rightW = tft.textWidth(right, 1);
  tft.setCursor(8, y0 + 40);
  tft.print(left);
  tft.setCursor(w - 8 - rightW, y0 + 40);
  tft.print(right);

  tft.drawFastHLine(0,y0+HEADER_H,w,GREEN); tft.drawFastHLine(0,y0+HEADER_H+1,72,MortalUI::CYAN);
}

static void drawHeaderSelCounter() {
  const int w = tft.width();
  const int y0 = STATUS_BAR_H;
  String right = entries.empty()
    ? String("0/0")
    : String(sel + 1) + "/" + String((int)entries.size());
  int rightW = tft.textWidth(right, 1);
  tft.fillRect(w - 8 - max(rightW, 40), y0 + 38, max(rightW, 40) + 4, 14, FEATURE_BG);
  tft.setTextFont(1);
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  tft.setCursor(w - 8 - rightW, y0 + 40);
  tft.print(right);
}

static void drawListRow(int idx, int y, int rowH, bool selected) {
  const int x = 8;
  const int w = tft.width() - 16;
  uint16_t bg = selected ? UI_FG : FEATURE_BG;
  uint16_t fg = selected ? UI_ICON : UI_TEXT;

  tft.fillRect(x, y, w, rowH - 1, bg);
  tft.drawLine(x, y + rowH - 1, x + w, y + rowH - 1, UI_LINE);

  tft.setTextFont(1);
  tft.setTextColor(fg, bg);
  String label = entries[idx].name;
  if (entries[idx].isDir && !entries[idx].isUp) label = label + "/";
  label = ellipsize(label, w - 80, 1);
  tft.setCursor(x + 4, y + 6);
  tft.print(label);

  String right = entries[idx].isDir ? "DIR" : "";
  if (!entries[idx].isDir && !entries[idx].isUp) {
    char sbuf[16];
    uint32_t kb = (entries[idx].size + 1023) / 1024;
    snprintf(sbuf, sizeof(sbuf), "%lukB", (unsigned long)kb);
    right = sbuf;
  }
  if (right.length()) {
    int tw = tft.textWidth(right, 1);
    tft.setCursor(x + w - tw - 6, y + 6);
    tft.print(right);
  }
}

static void drawListScrollbar(int top, int bottom, int start, int maxVisible) {
  if ((int)entries.size() <= maxVisible) {
    return;
  }
  int scrollBarX = tft.width() - 6;
  int scrollBarHeight = bottom - top - 6;
  int scrollBarY = top + 3;
  int indicatorHeight = (maxVisible * scrollBarHeight) / (int)entries.size();
  if (indicatorHeight < 6) indicatorHeight = 6;
  int indicatorY = scrollBarY;
  indicatorY = scrollBarY + (start * (scrollBarHeight - indicatorHeight)) /
                            max(1, (int)entries.size() - maxVisible);
  tft.fillRect(scrollBarX, scrollBarY, 3, scrollBarHeight, UI_LINE);
  tft.fillRect(scrollBarX, indicatorY, 3, indicatorHeight, UI_ACCENT);
}

static int s_lastListSel = -1;
static int s_lastListStart = -1;

static void resetListDrawCache() {
  s_lastListSel = -1;
  s_lastListStart = -1;
}

static void drawList(bool full = true) {
  int top, bottom, rowH, maxVisible;
  listLayout(top, bottom, rowH, maxVisible);

  if (!isSDCardAvailable(false)) { // Mark 1.33 draw path: cache only
    tft.fillRect(0, top, tft.width(), bottom - top, COL_BG);
    tft.setTextFont(2);
    tft.setTextColor(UI_WARN, COL_BG);
    tft.drawCentreString("SD not mounted", tft.width() / 2, top + 30, 2);
    resetListDrawCache();
    return;
  }

  if (entries.empty()) {
    tft.fillRect(0, top, tft.width(), bottom - top, COL_BG);
    tft.setTextFont(2);
    tft.setTextColor(UI_TEXT, COL_BG);
    tft.drawCentreString("Empty folder", tft.width() / 2, top + 30, 2);
    resetListDrawCache();
    return;
  }

  clampSel();
  ensureSelectionVisible(maxVisible);

  int start = listStart;
  int end = min((int)entries.size(), start + maxVisible);

  const bool windowChanged = full || s_lastListSel < 0 || s_lastListStart != start;
  if (windowChanged) {
    tft.fillRect(0, top, tft.width(), bottom - top, COL_BG);
    for (int i = start; i < end; ++i) {
      int y = top + (i - start) * rowH;
      drawListRow(i, y, rowH, i == sel);
    }
    drawListScrollbar(top, bottom, start, maxVisible);
    drawHeaderSelCounter();
    s_lastListSel = sel;
    s_lastListStart = start;
    return;
  }

  if (s_lastListSel != sel) {
    drawHeaderSelCounter();
    const int oldSel = s_lastListSel;
    const int newSel = sel;
    if (oldSel >= start && oldSel < end) {
      drawListRow(oldSel, top + (oldSel - start) * rowH, rowH, false);
    }
    if (newSel >= start && newSel < end) {
      drawListRow(newSel, top + (newSel - start) * rowH, rowH, true);
    }
    s_lastListSel = sel;
  }
}

static void drawBrowserFooter() {
  if (featureHasTouchNavBar()) {
    sdFmUpdateBrowserNavLabels();
    return;
  }
  bool sdOk = isSDCardAvailable(false); // Mark 1.33 draw path: cache only
  bool hasSel = !entries.empty();
  bool selIsUp = false;
  if (hasSel) {
    clampSel();
    selIsUp = entries[sel].isUp;
  }

  FeatureUI::drawFooterBg();
  FeatureUI::layoutFooter4(
    browserBtns,
    "Exit",    ButtonStyle::Secondary,
    "Open",    ButtonStyle::Primary,
    "Delete",  ButtonStyle::Danger,
    "Refresh", ButtonStyle::Secondary,
    false,
    (!sdOk || !hasSel),
    (!sdOk || !hasSel || selIsUp),
    false
  );
  for (auto& b : browserBtns) FeatureUI::drawButton(b);
}

static void drawBrowserPage(bool full) {
  page = Page::Browser;
  if (full) {
    featureClearContent(COL_BG);
    currentBatteryVoltage = readBatteryVoltage();
    drawStatusBar(currentBatteryVoltage, true);
    drawHeader("SD File Manager");
    drawBrowserFooter();
    drawList(true);
    sdFmRestoreNavChrome();
    uiDirty = false;
    return;
  }

  drawList(false);
  uiDirty = false;
}

static void drawInfoPage() {
  page = Page::Info;
  featureClearContent(COL_BG);
  currentBatteryVoltage = readBatteryVoltage();
  drawStatusBar(currentBatteryVoltage, true);
  drawHeader("File info");

  if (featureHasTouchNavBar()) {
    sdFmUpdateInfoNavLabels();
  } else {
    FeatureUI::drawFooterBg();
    FeatureUI::layoutFooter2(
      infoBtns,
      "Back",   ButtonStyle::Secondary,
      "Delete", ButtonStyle::Danger,
      false, (entries.empty() || !isSDCardAvailable(false)) // Mark 1.33 draw path
    );
    for (auto& b : infoBtns) FeatureUI::drawButton(b);
  }

  const int top = STATUS_BAR_H + HEADER_H + 6;
  const int bottom = sdFmContentBottom();
  tft.fillRect(0, top, tft.width(), bottom - top, COL_BG);

  if (entries.empty()) {
    tft.setTextFont(2);
    tft.setTextColor(UI_TEXT, COL_BG);
    tft.drawCentreString("No selection", tft.width()/2, top + 24, 2);
    uiDirty = false;
    return;
  }

  clampSel();
  const Entry& e = entries[sel];

  tft.setTextFont(2);
  tft.setTextColor(UI_TEXT, COL_BG);
  tft.setCursor(8, top + 10);
  tft.print("Name:");
  tft.setCursor(70, top + 10);
  tft.print(ellipsize(e.name, tft.width() - 78, 2)); // Mark 1.25 no clip

  tft.setCursor(8, top + 34);
  tft.print("Type:");
  tft.setCursor(70, top + 34);
  tft.print(e.isDir ? "Folder" : "File");

  if (!e.isDir) {
    tft.setCursor(8, top + 58);
    tft.print("Size:");
    tft.setCursor(70, top + 58);
    tft.print(String(e.size) + " B");
  }

  tft.setTextFont(1);
  tft.setCursor(8, top + 88);
  tft.print("Path:");
  tft.setCursor(8, top + 102);
  tft.print(ellipsize(e.path, tft.width() - 16, 1));

  sdFmRestoreNavChrome();
  uiDirty = false;
}

static void drawConfirmDeletePage() {
  page = Page::ConfirmDelete;
  featureClearContent(COL_BG);
  currentBatteryVoltage = readBatteryVoltage();
  drawStatusBar(currentBatteryVoltage, true);
  drawHeader("Confirm delete");

  if (featureHasTouchNavBar()) {
    sdFmUpdateConfirmNavLabels();
  } else {
    FeatureUI::drawFooterBg();
    FeatureUI::layoutFooter2(
      confirmBtns,
      "Cancel", ButtonStyle::Secondary,
      "Delete", ButtonStyle::Danger,
      false, false
    );
    for (auto& b : confirmBtns) FeatureUI::drawButton(b);
  }

  const int top = STATUS_BAR_H + HEADER_H + 6;
  const int bottom = sdFmContentBottom();
  tft.fillRect(0, top, tft.width(), bottom - top, COL_BG);

  tft.setTextFont(2);
  tft.setTextColor(UI_WARN, COL_BG);
  tft.drawCentreString("Delete selected item?", tft.width()/2, top + 18, 2);

  if (!entries.empty()) {
    const Entry& e = entries[sel];
    tft.setTextFont(1);
    tft.setTextColor(UI_TEXT, COL_BG);
    tft.drawCentreString(ellipsize(e.name, tft.width() - 16, 1).c_str(), tft.width()/2, top + 48, 1);
  }

  sdFmRestoreNavChrome();
  uiDirty = false;
}

static bool deleteSelected(String* errOut = nullptr) {
  if (entries.empty()) { if (errOut) *errOut = "Nothing selected"; return false; }
  clampSel();
  const Entry e = entries[sel];
  if (e.isUp) { if (errOut) *errOut = "Cannot delete .."; return false; }

  if (!isSDCardAvailable()) { if (errOut) *errOut = "SD not mounted"; return false; }

  bool ok = false;
  if (e.isDir) {
    // ESP32 FS supports rmdir. If directory is not empty it will fail.
    ok = sdRmdirCompat(e.path);
  } else {
    ok = sdRemoveCompat(e.path);
  }
  if (!ok) {
    if (errOut) *errOut = "Delete failed";
    return false;
  }
  return true;
}

static void openSelected() {
  if (entries.empty()) return;
  clampSel();
  const Entry& e = entries[sel];

  if (e.isDir) {
    String err;
    if (!reloadDir(normalizePath(e.path), &err)) {
      drawBrowserPage();
      String msg = err.length() ? err : "Failed";
      msg += "\n";
      msg += e.path;
      showNotification("Open", msg.c_str());
      delay(600);
      return;
    }
    drawBrowserPage();
    return;
  }
  drawInfoPage();
}

static bool hitListRow(int x, int y, int& outIdx) {
  int top, bottom, rowH, maxVisible;
  listLayout(top, bottom, rowH, maxVisible);
  if (y < top || y >= bottom) return false;

  ensureSelectionVisible(maxVisible);
  int start = listStart;
  int end = min((int)entries.size(), start + maxVisible);

  int row = (y - top) / rowH;
  int idx = start + row;
  if (idx < start || idx >= end) return false;
  outIdx = idx;
  return true;
}

static void handleTap(int x, int y) {
  if (page == Page::Browser) {
    int idx = -1;
    if (hitListRow(x, y, idx)) {
      soundPlay(idx != sel ? SoundFx::Move : SoundFx::Select); // Mark 1.33 SD FM was silent
      if (idx != sel) {
        sel = idx;
        clampSel();
        drawBrowserPage(false);
      } else {
        openSelected();
      }
      delay(140);
      return;
    }

    int f = -1;
    if (!featureHasTouchNavBar()) {
      f = FeatureUI::hit(browserBtns, 4, x, y);
    }
    if (f >= 0) {
      soundPlay(SoundFx::Select); // Mark 1.33 SD FM footer click
      FeatureUI::drawButton(browserBtns[f], true);
      delay(90);
      FeatureUI::drawButton(browserBtns[f], false);
      delay(90);

      if (f == 0) { feature_exit_requested = true; return; }          // Exit
      if (f == 1) { openSelected(); delay(120); return; }             // Open
      if (f == 2) {                                                   // Delete
        if (!entries.empty() && isSDCardAvailable() && !entries[sel].isUp) {
          drawConfirmDeletePage();
        }
        delay(120);
        return;
      }
      if (f == 3) { reloadDir(cwd, nullptr); drawBrowserPage(true); delay(120); return; } // Refresh
    }
  }
  else if (page == Page::Info) {
    int f = -1;
    if (!featureHasTouchNavBar()) {
      f = FeatureUI::hit(infoBtns, 2, x, y);
    }
    if (f >= 0) {
      soundPlay(SoundFx::Select); // Mark 1.33 SD FM footer click
      FeatureUI::drawButton(infoBtns[f], true);
      delay(90);
      FeatureUI::drawButton(infoBtns[f], false);
      delay(90);

      if (f == 0) { drawBrowserPage(); delay(120); return; }         // Back
      if (f == 1) { drawConfirmDeletePage(); delay(120); return; }   // Delete
    }
  }
  else if (page == Page::ConfirmDelete) {
    int f = -1;
    if (!featureHasTouchNavBar()) {
      f = FeatureUI::hit(confirmBtns, 2, x, y);
    }
    if (f >= 0) {
      soundPlay(SoundFx::Select); // Mark 1.33 SD FM footer click
      FeatureUI::drawButton(confirmBtns[f], true);
      delay(90);
      FeatureUI::drawButton(confirmBtns[f], false);
      delay(90);

      if (f == 0) {                                                  // Cancel
        drawBrowserPage();
        delay(120);
        return;
      }
      if (f == 1) {                                                  // Delete
        String err;
        bool ok = deleteSelected(&err);
        soundPlay(ok ? SoundFx::Success : SoundFx::Error); // Mark 1.33
        if (!ok) {
          showNotification("Delete", err.c_str());
          delay(500);
        }
        reloadDir(cwd, nullptr);
        drawBrowserPage();
        delay(120);
        return;
      }
    }
  }
}

void setup() {
  // Reaudit 28: pause bg radio/wardriver before any SD mount or
  // reload (was remounting FatFS under the wardriver log).
  pauseBackgroundRadioTasks();
  sdRetryMount();
  s_sdFmNavHeld[0] = isTouchNavButtonPressed(BTN_LEFT); // reaudit 29
  s_sdFmNavHeld[1] = isTouchNavButtonPressed(BTN_DOWN);
  s_sdFmNavHeld[2] = isTouchNavButtonPressed(BTN_SELECT);
  s_sdFmNavHeld[3] = isTouchNavButtonPressed(BTN_UP);
  s_sdFmNavHeld[4] = isTouchNavButtonPressed(BTN_RIGHT);
  sdFmResetNavLabelCache();
  page = Page::Browser;
  cwd = "/";
  sel = 0;
  uiDirty = true;
  reloadDir("/", nullptr);
  currentBatteryVoltage = readBatteryVoltage();
  drawStatusBar(currentBatteryVoltage, true);
  drawBrowserPage();
}

void loop() {
  updateStatusBar();
  if (featureHasTouchNavBar()) {
    maintainTouchNavBar();
  }
  sdFmHandleNavButtons();
  if (feature_exit_requested) {
    return;
  }
  if (uiDirty) {
    switch (page) {
      case Page::Browser:        drawBrowserPage(true); break;
      case Page::Info:           drawInfoPage(); break;
      case Page::ConfirmDelete:  drawConfirmDeletePage(); break;
    }
  }

  // Physical navigation (kept for devices without touch nav bar).
  if (!featureHasTouchNavBar() && isButtonPressed(BTN_UP)) {
    soundPlay(SoundFx::Move); // Mark 1.33
    if (page == Page::Browser && !entries.empty()) { sel--; clampSel(); drawBrowserPage(false); }
    delay(160);
    return;
  }
  if (!featureHasTouchNavBar() && isButtonPressed(BTN_DOWN)) {
    soundPlay(SoundFx::Move); // Mark 1.33
    if (page == Page::Browser && !entries.empty()) { sel++; clampSel(); drawBrowserPage(false); }
    delay(160);
    return;
  }

  int x, y;
  bool touched = readTouchXY(x, y);
  if (!touched) {
    if (touchActive && !touchDragging) {
      handleTap(touchStartX, touchStartY);
    }
    touchActive = false;
    touchDragging = false;
    scrollAccumY = 0;
    delay(5); // Mark 1.33 idle yield (was busy-spin)
    return;
  }

  if (!touchActive) {
    touchActive = true;
    touchDragging = false;
    touchStartX = x;
    touchStartY = y;
    touchLastY = y;
    scrollAccumY = 0;
    return;
  }

  if (page == Page::Browser) {
    int top, bottom, rowH, maxVisible;
    listLayout(top, bottom, rowH, maxVisible);
    bool canScroll = (touchStartY >= top && touchStartY < bottom);

    int dy = y - touchLastY;
    touchLastY = y;

    if (!touchDragging && canScroll) {
      if (abs(y - touchStartY) > 8) {
        touchDragging = true;
      }
    }

    if (touchDragging && canScroll) {
      scrollAccumY += dy;
      int steps = scrollAccumY / rowH;
      if (steps != 0) {
        listStart -= steps;
        clampListStart(maxVisible);
        if (!entries.empty()) {
          if (sel < listStart) sel = listStart;
          if (sel >= listStart + maxVisible) sel = min((int)entries.size() - 1, listStart + maxVisible - 1);
        }
        drawBrowserPage(false);
        scrollAccumY -= steps * rowH;
      }
    }
  }

  return;
}

} // namespace SdFileManager

namespace TouchCalib {
/* Mark 1.19: Bruce calibrateTouch() flow (fork core/settings.cpp),
 * adapted only for DIV portrait rotation 2 display. Bruce: arrows
 * at the actual screen corners, wait release, wait touch, average
 * 6 getPointRaw() samples 18 ms apart, wait release, next corner.
 * No quadrant gates, no extrapolation, no median/hold inventions
 * (1.15-1.18 complexity is deleted). Raw here is Bruce raw:
 * x = xraw = Y-command, y = yraw = X-command. Stored params are
 * Bruce x0/x1 = Y-cmd min/max, y0/y1 = X-cmd min/max, rot flags 0,
 * in settings fields touchXMin/Max, touchYMin/Max. */
static int stepIdx = 0;
static uint16_t xs[4], ys[4]; // Bruce raw x (Y-cmd), y (X-cmd)

static void drawTarget(int corner){
  tft.fillScreen(UI_BG);
  tft.setTextColor(UI_TEXT, UI_BG);
  tft.setCursor(52, 138);
  tft.print("Touch the corner");
  tft.setCursor(52, 158);
  tft.printf("corner %d/4", corner + 1);
  // Bruce drawArrow: tip at the exact corner
  const int16_t len = 28, head = 8;
  const bool right = corner == 1 || corner == 2;
  const bool bottom = corner >= 2;
  const int16_t x0 = right ? TFT_WIDTH - 1 : 0;
  const int16_t y0 = bottom ? TFT_HEIGHT - 1 : 0;
  const int16_t sx = right ? -1 : 1;
  const int16_t sy = bottom ? -1 : 1;
  tft.drawLine(x0 + sx * len, y0 + sy * len, x0, y0, UI_ICON);
  tft.drawLine(x0, y0, x0 + sx * head, y0, UI_ICON);
  tft.drawLine(x0, y0, x0, y0 + sy * head, UI_ICON);
  tft.drawCircle(x0 + sx * 14, y0 + sy * 14, 10, UI_ICON);
}

void setup(){
  stepIdx=0;
  touchResetState();
  drawTarget(0);
}

void loop(){
  if (stepIdx>=4){
    uint16_t x0 = xs[0], x1 = xs[0], y0 = ys[0], y1 = ys[0];
    for (int i = 1; i < 4; i++) {
      if (xs[i] < x0) x0 = xs[i];
      if (xs[i] > x1) x1 = xs[i];
      if (ys[i] < y0) y0 = ys[i];
      if (ys[i] > y1) y1 = ys[i];
    }
    auto& s = settings();
    Serial.printf("[touch] cal corners raw TL=(%u,%u) TR=(%u,%u) BR=(%u,%u) BL=(%u,%u)\n",
                  xs[0], ys[0], xs[1], ys[1], xs[2], ys[2], xs[3], ys[3]);
    Serial.printf("[touch] cal Bruce params x0=%u x1=%u y0=%u y1=%u\n", x0, x1, y0, y1);
    const bool calValid = settingsTouchCalValid(x0, x1, y0, y1);
    if (calValid) {
      s.touchXMin = x0; s.touchXMax = x1;
      s.touchYMin = y0; s.touchYMax = y1;
      settingsMarkTouchCalibrated(); // Mark 1.33 only a valid cal counts
    } else if (settingsTouchCalibrated()) {
      // Keep the previous good calibration; a failed re-cal must not
      // overwrite it with defaults or be accepted as the new cal.
      Serial.println("[touch] cal REJECTED (implausible span), keeping previous cal");
    } else {
      Serial.println("[touch] cal REJECTED (implausible span), defaults, NOT marked calibrated");
      settingsApplyBoardTouchDefaults();
    }
    bool ok = settingsSave(); // SD primary + NVS mirror (flag as-is)
    soundPlay(calValid && ok ? SoundFx::Success : SoundFx::Error); // Mark 1.33
    setupTouchscreen(); // push params into driver (Bruce setTouch)
    touchResetState();
    tft.fillScreen(UI_BG);
    tft.setTextColor(ok && calValid ? UI.ok : UI.warn, UI_BG);
    tft.setCursor(16, 8);
    // Reaudit 29: message must match what actually happened
    // (kept previous cal vs defaults vs save failure).
    tft.print(calValid ? (ok ? "Calibration Saved" : "Save FAILED")
              : (settingsTouchCalibrated() ? "Cal rejected, kept old"
                                           : "Cal rejected, defaults"));
    tft.setTextColor(UI_TEXT, UI_BG);
    tft.setCursor(30,28);
    tft.printf("x0=%u x1=%u", s.touchXMin, s.touchXMax);
    tft.setCursor(30,48);
    tft.printf("y0=%u y1=%u", s.touchYMin, s.touchYMax);
    if (!calValid) {
      tft.setCursor(30,68);
      tft.printf("rejected x0=%u x1=%u y0=%u y1=%u", x0, x1, y0, y1);
    }
    { const unsigned long holdT0 = millis(); // hold for photo, ticking caps
      while (millis() - holdT0 < 5000) { powerStableTick(); delay(50); } }
    feature_exit_requested = true;
    return;
  }

  // Bruce readRawPoint, verbatim flow (live raw text added for video)
  // Mark 1.30: 30s/corner timeout. Old code waited forever: dead or
  // disconnected touch = boot trapped in calibration permanently.
  // Mark 1.33: on timeout keep existing/default params and proceed
  // to the menu, but do NOT mark calibrated -- a failed/timed-out
  // cal is not permanently accepted; next boot retries (bounded
  // 30 s) and Tools -> Touch Calibrate can redo it any time.
  unsigned long lastDraw = 0;
  const unsigned long calT0 = millis();
  while (isTouchDown() && millis() - calT0 < 30000) { powerStableTick(); delay(10); }
  while (!isTouchDown()) {                       // wait touch
    powerStableTick(); // reaudit 3: TouchCal loop lifts caps/CPU
    if (millis() - calT0 >= 30000) {
      Serial.println("[touch] cal TIMEOUT, keeping params, NOT marked calibrated");
      soundPlay(SoundFx::Error); // Mark 1.33
      setupTouchscreen();
      touchResetState();
      feature_exit_requested = true;
      return;
    }
    if (millis() - lastDraw >= 200) {
      lastDraw = millis();
      tft.fillRect(0, 178, TFT_WIDTH, 20, UI_BG);
      tft.setTextColor(UI_TEXT, UI_BG);
      tft.setCursor(52, 182);
      tft.print("raw=(--,--) z=--");
    }
    delay(10);
  }
  /* Reaudit 29: average VALID samples only. The old loop ignored
   * readTouchRawXY's result, so a lifted/weak finger averaged in
   * zeros/garbage and poisoned the corner. Need >=3 good samples
   * out of up to 20 tries, else re-ask for the same corner. */
  uint32_t sx = 0, sy = 0;
  int good = 0;
  int16_t rz = 0;
  for (int attempt = 0; attempt < 20 && good < 6; ++attempt) {
    int16_t rx = 0, ry = 0;
    if (readTouchRawXY(rx, ry, 200, &rz) &&
        rx > 50 && rx < 4050 && ry > 50 && ry < 4050) {
      sx += (uint16_t)rx;
      sy += (uint16_t)ry;
      good++;
    }
    delay(18);
  }
  if (good < 3) {
    soundPlay(SoundFx::Error);
    tft.fillRect(0, 178, TFT_WIDTH, 20, UI_BG);
    tft.setTextColor(UI.warn, UI_BG);
    tft.setCursor(40, 182);
    tft.print("Weak touch - try again");
    { const unsigned long relT0 = millis();
      while (isTouchDown() && millis() - relT0 < 10000) { powerStableTick(); delay(10); } }
    drawTarget(stepIdx); // same corner again, do not advance
    return;
  }
  xs[stepIdx] = (uint16_t)(sx / (uint32_t)good);
  ys[stepIdx] = (uint16_t)(sy / (uint32_t)good);
  soundPlay(SoundFx::Key); // Mark 1.33 corner accepted click
  Serial.printf("[touch] cal corner %d raw=(%u,%u) z=%d\n",
                stepIdx, xs[stepIdx], ys[stepIdx], rz);
  tft.fillRect(0, 178, TFT_WIDTH, 20, UI_BG);
  tft.setTextColor(UI.ok, UI_BG);
  tft.setCursor(52, 182);
  tft.printf("raw=(%u,%u) z=%d", xs[stepIdx], ys[stepIdx], rz);
  { const unsigned long relT0 = millis();
    while (isTouchDown() && millis() - relT0 < 10000) { powerStableTick(); delay(10); } }
  stepIdx++;
  if (stepIdx<4) drawTarget(stepIdx);
}
}

namespace TouchTest {
/* Mark 1.14: crosshair at mapped point + raw/mapped coords, so offset
 * direction is visible in one photo. Long-press 2.5 s anywhere exits. */
static int lastX = -1, lastY = -1;
static unsigned long pressSince = 0;
static void drawBase() {
  tft.fillScreen(UI_BG);
  tft.setTextColor(UI_TEXT, UI_BG);
  tft.setCursor(8, 8);
  tft.print("Touch Test - tap anywhere");
  tft.setCursor(8, 28);
  tft.print("Long-press 2.5s = exit");
  auto& s = settings();
  tft.setCursor(8, 48);
  tft.printf("x0=%u x1=%u (Y-cmd)", s.touchXMin, s.touchXMax);
  tft.setCursor(8, 68);
  tft.printf("y0=%u y1=%u (X-cmd)", s.touchYMin, s.touchYMax);
}
void setup(){ lastX = lastY = -1; pressSince = 0; touchResetState(); drawBase(); }
void loop(){
  int16_t rx = 0, ry = 0, rz = 0;
  if (!readTouchRawXY(rx, ry, 200, &rz)) { pressSince = 0; delay(20); return; }
  if (!pressSince) pressSince = millis();
  if (millis() - pressSince > 2500) { feature_exit_requested = true; return; }
  int x = 0, y = 0;
  if (!readTouchXY(x, y)) { delay(20); return; } // Bruce hal math
  if (abs(x - lastX) > 3 || abs(y - lastY) > 3) {
    lastX = x; lastY = y;
    drawBase();
    tft.drawCircle(x, y, 10, UI_ICON);
    tft.drawLine(x - 16, y, x + 16, y, UI_ICON);
    tft.drawLine(x, y - 16, x, y + 16, UI_ICON);
    tft.fillCircle(x, y, 3, UI_ICON);
    tft.setTextColor(UI_TEXT, UI_BG);
    tft.setCursor(8, 92);
    tft.printf("raw=(%d,%d) z=%d", rx, ry, rz);
    tft.setCursor(8, 112);
    tft.printf("mapped=(%d,%d)", x, y);
    Serial.printf("[touchtest] raw=(%d,%d) z=%d mapped=(%d,%d)\n", rx, ry, rz, x, y);
  }
  delay(20);
}
}

/* Mark 1.20: HAT RF module probe. NM-CYD-C5 + NM-RF-HAT: CC1101 and
 * nRF24 share CS9/CE8 behind the hardware RF switch, so entering a
 * radio feature with the switch in the wrong position used to fail
 * silently (empty scans / dead jammer). Probe the chip ID over the
 * display SPI instance (Bruce rule: never re-begin that bus) and warn
 * on screen when nothing answers. Read-only register reads only. */
void waitTouchLift() {
  const unsigned long t0 = millis();
  while (isTouchDownDismiss() && millis() - t0 < 1500) delay(5);
  resetTouchNavHeldState();
}

bool rfModuleCheckOrWarn(bool cc1101) {
#if defined(BOARD_NM_CYD_C5)
  sdReleaseOtherChipSelects();
  pinMode(SD_CS, OUTPUT); digitalWrite(SD_CS, HIGH);
  pinMode(CE_PIN_1, INPUT); // Mark 1.25 GPIO8=GDO0/SCL, never drive
  pinMode(CSN_PIN_1, OUTPUT); digitalWrite(CSN_PIN_1, HIGH);
  uint8_t b0 = 0xFF, b1 = 0xFF;
  {
    SPIClass& spi = tft.getSPIinstance();
    spi.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
    if (cc1101) {
      // Mark 1.22 stricter probe: PARTNUM (0x30|0xC0) high nibble must
      // be 0 and VERSION (0x31|0xC0) a known CC1101 revision, so a
      // floating/wrong-module MISO cannot pass as "present".
      digitalWrite(CSN_PIN_1, LOW);
      spi.transfer(0xF0);
      b0 = spi.transfer(0x00);  // PARTNUM
      digitalWrite(CSN_PIN_1, HIGH);
      digitalWrite(CSN_PIN_1, LOW);
      spi.transfer(0xF1);
      b1 = spi.transfer(0x00);  // VERSION
      digitalWrite(CSN_PIN_1, HIGH);
    } else {
      digitalWrite(CSN_PIN_1, LOW);
      b0 = spi.transfer(0x00);  // nRF24 R_REGISTER CONFIG -> STATUS byte
      b1 = spi.transfer(0xFF);  // CONFIG value
      digitalWrite(CSN_PIN_1, HIGH);
    }
    spi.endTransaction();
  }
  const bool present = cc1101 ? ((b0 & 0xF0) == 0x00 &&
                                 (b1 == 0x03 || b1 == 0x04 || b1 == 0x14))
                              : (b0 != 0x00 && b0 != 0xFF && b1 != 0xFF && (b1 & 0x80) == 0); // Mark 1.25 CONFIG reserved bit
  Serial.printf("[rf] %s probe: %02X %02X -> %s\n",
                cc1101 ? "CC1101" : "nRF24", b0, b1,
                present ? "found" : "NOT FOUND (HAT switch?)");
  if (present) return true;
  soundPlay(SoundFx::Error); // Mark 1.29 HAT switch warning was silent
  tft.fillScreen(UI_BG);
  tft.fillRoundRect(10, 80, 220, 150, 8, UI_FG); // Mark 1.25 themed card
  tft.drawRoundRect(10, 80, 220, 150, 8, UI_LINE);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(UI_ICON, UI_FG);
  tft.drawString(cc1101 ? "CC1101 not found" : "nRF24 not found", 120, 110, 4);
  tft.setTextColor(UI_TEXT, UI_FG);
  tft.drawString("Set HAT switch to:", 120, 150, 2);
  tft.drawString(cc1101 ? "Switch 4 = CC1101" : "Switch 3 = nRF24", 120, 172, 2); // Mark 1.30 exact switch number
  tft.setTextColor(UI_DIM_TEXT, UI_FG);
  tft.drawString("Tap to go back", 120, 210, 2);
  tft.setTextDatum(TL_DATUM);
  waitTouchLift(); // Mark 1.32 selecting tap must not dismiss warning
  const unsigned long t0 = millis();
  while (millis() - t0 < 4000) {
    if (isTouchDownDismiss()) break;
    delay(20);
  }
  waitTouchLift(); // Mark 1.22: tap must not leak into the next screen
  return false;
#else
  (void)cc1101;
  return true;
#endif
}
