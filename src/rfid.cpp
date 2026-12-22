#include "rfid.h"

#include <Adafruit_PN532.h>
#include <Wire.h>
#include <SPI.h>
#include <Arduino.h>
#include <cstdio>
#include <cstring>

#include "SettingsStore.h"
#include "Touchscreen.h"
#include "icon.h"
#include "utils.h"
#include "shared.h"
// Green Matrix background everywhere (no black text boxes).
#ifdef TFT_BLACK
#undef TFT_BLACK
#endif
#define TFT_BLACK FEATURE_BG

#ifndef RFID_UID_CLONE
#define RFID_UID_CLONE 1
#endif

/** Passive listen max wait (ms). Old 60000 felt like “~1 minute” when no tag. Override in build flags if needed. */
#ifndef RFID_TAG_LISTEN_TIMEOUT_MS
#define RFID_TAG_LISTEN_TIMEOUT_MS 20000
#endif
/** Clone flow waits for source / blank tag (ms). */
#ifndef RFID_CLONE_PHASE_TIMEOUT_MS
#define RFID_CLONE_PHASE_TIMEOUT_MS 45000
#endif
/** Jam / disrupt: wait for external reader to poll target (ms). 0 = until Stop. */
#ifndef RFID_TARGET_WAIT_TIMEOUT_MS
#define RFID_TARGET_WAIT_TIMEOUT_MS 120000
#endif

#if defined(BOARD_NM_CYD_C5)
/* Mark 1.21: NM-RF-HAT PN532 is wired I2C (SDA9/SCL8), NOT SPI.
 * The old software-SPI construction bitbanged the display SPI pins
 * (SCK6/MISO2/MOSI7/SS9) at a chip that is not on that bus, which
 * hung/corrupted the shared bus on RFID entry. IRQ/RST not wired
 * on the HAT header path -> -1 (lib skips reset, polls RDY). */
static Adafruit_PN532 s_nfc((uint8_t)-1, (uint8_t)-1, &Wire);
#else
static Adafruit_PN532 s_nfc(PN532_SCK, PN532_MISO, PN532_MOSI, PN532_SS);
#endif
static bool s_hwOk = false;
static bool s_probeCancelled = false;
#if defined(BOARD_NM_CYD_C5)
/* Mark 1.31: if a previous session died mid-transfer SDA can be held
 * low; clock SCL up to 9 times + STOP before Wire.begin. */
static void rfidI2cBusClear() {
  pinMode(9, INPUT_PULLUP); // SDA
  if (digitalRead(9) == HIGH) return;
  pinMode(8, OUTPUT);       // SCL
  for (int i = 0; i < 9 && digitalRead(9) == LOW; i++) {
    digitalWrite(8, LOW); delayMicroseconds(5);
    digitalWrite(8, HIGH); delayMicroseconds(5);
  }
  pinMode(9, OUTPUT);
  digitalWrite(9, LOW); delayMicroseconds(5);
  digitalWrite(8, HIGH); delayMicroseconds(5);
  digitalWrite(9, HIGH); // STOP
  pinMode(9, INPUT_PULLUP);
  pinMode(8, INPUT_PULLUP);
}
#endif
static bool s_attached = false; // Mark 1.24 idempotent attach
static uint32_t s_pn532ClockHz = 400000; // verified in begin(), 100k fallback
static char s_pn532VerStr[28] = "";
static bool s_rfidRetrySession = false;
static FeatureUI::Button s_rfFoot[2];

/* NullTag-style card family */
enum CardType { UNKNOWN, MIFARE_CLASSIC, MIFARE_ULTRALIGHT, NTAG, MIFARE_DESFIRE };

enum class RfidUiEvt { None, Back, Primary };

static void rfidAttachBus() {
  if (s_attached) return; // Mark 1.24: no duplicate begin/SAM/retries
#if defined(BOARD_NM_CYD_C5)
  rfidI2cBusClear();
  Wire.begin(9, 8); // SDA9 / SCL8
  Wire.setTimeOut(100); Wire.setClock(s_pn532ClockHz); // verified clock (400k or 100k fallback)
#endif
  if (s_hwOk) {
    s_nfc.begin(); // wakeup SAMConfig inside lib; no explicit second SAM
#if defined(BOARD_NM_CYD_C5)
    Wire.setClock(s_pn532ClockHz); // lib begin() re-runs Wire.begin()
#endif
    s_nfc.setPassiveActivationRetries(0x01);
  }
  s_attached = true;
}

/** Release PN532 bus and remount SD. Mark 1.22: on NM-CYD-C5 end I2C
 *  and restore GPIO9 (CS) OUTPUT/HIGH + GPIO8 (CE) INPUT so the HAT
 *  pins are not left as I2C after an NFC session. */
static void rfidRestoreBus() {
#if defined(BOARD_NM_CYD_C5)
  Wire.end();
  pinMode(9, INPUT_PULLUP); // Mark 1.24: never drive SDA/SCL push-pull
  pinMode(8, INPUT_PULLUP);
#endif
  s_attached = false;
#if !defined(BOARD_NM_CYD_C5)
  restoreSdAfterSharedSpi();
#endif
  // Mark 1.25: NM PN532 is I2C-only; SD remount here (x2 on exit)
  // was the multi-second Cancel freeze with no card inserted.
}
static bool rfidPn532Ready() {
#if defined(BOARD_NM_CYD_C5)
  if (Wire.requestFrom((uint8_t)0x24, (uint8_t)1) != 1) return false;
  return (Wire.read() & 0x01) != 0;
#else
  return true;
#endif
}

static void rfidPn532VerStr(uint32_t ver) {
  if (!ver) {
    s_pn532VerStr[0] = '\0';
    return;
  }
  snprintf(s_pn532VerStr, sizeof(s_pn532VerStr), "PN532 0x%06lX", (unsigned long)ver);
}

static void rfidReleaseNavButtons() {
  delay(12);
  for (int i = 0; i < 24; i++) { // Mark 1.25 cancel not frozen
    if (!isButtonPressed(BTN_SELECT) && !isButtonPressed(BTN_LEFT) &&
        !isButtonPressed(BTN_RIGHT) && !isButtonPressed(BTN_UP) &&
        !isButtonPressed(BTN_DOWN)) {
      break;
    }
    delay(5);
  }
}

static constexpr int kRfidScreenH = 320;
static constexpr int16_t kRfidToolbarY = 20;
static constexpr int16_t kRfidToolbarH = 16;
static constexpr int kRfidToolbarBottom = kRfidToolbarY + kRfidToolbarH;
static constexpr int kRfidIconBackX = 10;
static constexpr int kRfidIconSize = 16;
static bool s_rfidUiDrawn = false;

static int rfidContentBottom() {
  return featureHasTouchNavBar() ? touchNavContentBottomY() : kRfidScreenH;
}

static void rfidClearBody(uint16_t color = FEATURE_BG) {
  if (featureHasTouchNavBar()) {
    featureClearContent(color);
  } else {
    tft.fillScreen(color);
  }
}

static void rfidRedrawNavChrome() {
  redrawTouchButtonBar();
  maintainTouchNavBar();
}

static bool rfidSessionExitRequested() { return feature_exit_requested; }

static void rfidPollToolbar() {
  if (!feature_active) {
    return;
  }
  static unsigned long s_lastToolbarCheck = 0;
  if (millis() - s_lastToolbarCheck < 50) {
    return;
  }
  s_lastToolbarCheck = millis();
  int x = 0;
  int y = 0;
  if (!readTouchXY(x, y)) {
    return;
  }
  if (y > kRfidToolbarY && y < kRfidToolbarBottom && x > kRfidIconBackX &&
      x < (kRfidIconBackX + kRfidIconSize)) {
    feature_exit_requested = true;
  }
}

static bool rfidPumpSessionUi() {
  if (rfidSessionExitRequested()) {
    return true;
  }
  maintainTouchNavBar();
  rfidPollToolbar();
  if (s_rfidUiDrawn) {
    tft.drawFastHLine(0, kRfidToolbarY, TFT_WIDTH, UI_LINE);
    tft.drawFastHLine(0, kRfidToolbarBottom, TFT_WIDTH, UI_LINE);
  }
  return false;
}

static RfidUiEvt rfidPollFooter(FeatureUI::Button* btns, int n, bool mapSelectToPrimary) {
  if (isButtonPressed(BTN_LEFT)) {
    rfidReleaseNavButtons();
    return RfidUiEvt::Back;
  }
  if (n == 1 && isButtonPressed(BTN_SELECT)) {
    rfidReleaseNavButtons();
    return RfidUiEvt::Back;
  }
  if (mapSelectToPrimary && n >= 2 && isButtonPressed(BTN_SELECT)) {
    if (!btns[1].disabled) {
      rfidReleaseNavButtons();
      return RfidUiEvt::Primary;
    }
  }
  { // Mark 1.23: on-screen Stop/Cancel footer must work even with nav bar
    int fx = 0, fy = 0;
    if (readTouchXY(fx, fy)) {
      int h = FeatureUI::hit(btns, n, fx, fy);
      if (h >= 0 && !btns[h].disabled) {
        soundPlay(h == 0 ? SoundFx::Back : SoundFx::Select); // Mark 1.33
        rfidReleaseNavButtons();
        return h == 0 ? RfidUiEvt::Back : RfidUiEvt::Primary;
      }
    }
  }
  if (featureHasTouchNavBar()) {
    if (isTouchNavButtonPressedEdge(BTN_LEFT)) {
      rfidReleaseNavButtons();
      return RfidUiEvt::Back;
    }
    if (isTouchNavButtonPressedEdge(BTN_SELECT)) {
      if (mapSelectToPrimary && n >= 2 && !btns[1].disabled) {
        rfidReleaseNavButtons();
        return RfidUiEvt::Primary;
      }
      rfidReleaseNavButtons();
      return RfidUiEvt::Back;
    }
    return RfidUiEvt::None;
  }
  int x = 0, y = 0;
  if (!readTouchXYDismiss(x, y) && !readTouchXY(x, y)) {
    return RfidUiEvt::None;
  }
  int h = FeatureUI::hit(btns, n, x, y);
  if (h < 0) {
    return RfidUiEvt::None;
  }
  if (btns[h].disabled) {
    return RfidUiEvt::None;
  }
  rfidReleaseNavButtons();
  if (h == 0) {
    return RfidUiEvt::Back;
  }
  return RfidUiEvt::Primary;
}

static constexpr int RF_PAD_X = 10;
static constexpr int RF_RESULT_LINE_PX = 17;
static constexpr int RF_BODY_LINE_PX = 18;
static constexpr int RF_TAG_H = 14;
static constexpr int RF_TAG_GAP = 4;
/** Ignored — kept so session code need not change. */
static constexpr int RF_DYN_TOP_MAIN = 0;
static constexpr int RF_DYN_TOP_PROG = 0;

/** IR Record / 2.4GHz Scanner rhythm */
static constexpr int kRfidToolbarGap = 8;
static constexpr int kRfidBoxHeaderH = 15;
static constexpr int kRfidLineHeight = 12;
static constexpr int kRfidStatusY = kRfidToolbarBottom + kRfidToolbarGap;
static constexpr int kRfidStatusBoxH = 91;
static constexpr int kRfidLogGap = 4;
static constexpr int kRfidLogBoxH = 49;
static constexpr int kRfidLogBoxTop = kRfidStatusY + kRfidStatusBoxH + kRfidLogGap;
static constexpr int kRfidLogStartY = kRfidLogBoxTop + kRfidBoxHeaderH;
static constexpr int kRfidLogEndY = kRfidLogBoxTop + kRfidLogBoxH - 2;
static constexpr int kRfidDetailTop = kRfidLogBoxTop + kRfidLogBoxH + 4;
static constexpr int kRfidStatusLineCount = 6;
static constexpr int kRfidStatusTextY = kRfidStatusY + kRfidBoxHeaderH;
static constexpr int kRfidMaxLogLines = 48;
static constexpr int kRfidDetailPadX = RF_PAD_X;
static constexpr int kRfidDetailInnerW = 220;
static constexpr int kRfidDetailHeaderH = 18;

static int rfidHintY() {
  if (featureHasTouchNavBar()) {
    return rfidContentBottom() - 16;
  }
  return TFT_HEIGHT - FeatureUI::FOOTER_H - 16;
}

static int rfidDetailBottom() {
  if (featureHasTouchNavBar()) {
    return rfidContentBottom() - 8;
  }
  return rfidHintY() - 8;
}

static int rfidEffectiveDetailTop() {
  const int bottom = rfidDetailBottom();
  const int minDetailH = 80;
  int top = kRfidDetailTop;
  if (bottom - top < minDetailH) {
    top = bottom - minDetailH;
    const int logBottom = kRfidLogBoxTop + kRfidLogBoxH;
    if (top < logBottom + 2) {
      top = logBottom + 2;
    }
  }
  return top;
}

static int rfidDetailBodyTop() { return rfidEffectiveDetailTop() + kRfidBoxHeaderH + 2; }

static int rfidDetailLinesPerPage() {
  const int bodyBottom = rfidDetailBottom() - 4;
  const int n = (bodyBottom - rfidDetailBodyTop()) / kRfidLineHeight;
  return n < 1 ? 1 : n;
}

static bool s_rfidBoxesDrawn = false;
static bool s_rfidStatusStaticDrawn = false;
static bool s_rfidDetailBoxVisible = false;
static char s_featureInfoTitle[32];
static char s_featureInfoBody[640];
static bool s_featureInfoAvailable = false;
static char s_listenCenterLabel[24];
static String s_rfidLogBuffer[kRfidMaxLogLines];
static uint16_t s_rfidLogColor[kRfidMaxLogLines];
static int s_rfidLogIndex = 0;
static String s_rfidStatusLineText[kRfidStatusLineCount];
static uint16_t s_rfidStatusLineColor[kRfidStatusLineCount];

static void rfidPrintWrappedPageBg(int x, int y, int maxWidth, const char* text, int lineStepPx,
                                   uint16_t fg, uint16_t bg, int firstLine, int maxLines);
static int rfidCountWrappedLines(int maxWidth, const char* text);
static bool rfidDetailTagNeedsPill(const char* tagLabel);

static constexpr int kRfidInfoHeaderH = 18;
static constexpr int kRfidInfoTitleH = 15;
static constexpr int kRfidInfoPanelPad = 8;
static constexpr int kRfidInfoLinePx = 16;
/** Match Activity / log box chrome (drawRoundRect at x=4, w=TFT_WIDTH-8). */
static constexpr int kRfidInfoBoxX = 4;
static constexpr int kRfidInfoBoxW = TFT_WIDTH - 8;
static constexpr int kRfidInfoInnerX = 6;
static constexpr int kRfidInfoInnerW = TFT_WIDTH - 12;
static constexpr int kRfidInfoTextW = TFT_WIDTH - RF_PAD_X * 2;

static int rfidInfoPanelPageCountForLines(const char* body, int linesPerPage) {
  int total = rfidCountWrappedLines(kRfidInfoTextW, body);
  int pageCount = (total + linesPerPage - 1) / linesPerPage;
  return pageCount < 1 ? 1 : pageCount;
}

static int rfidDetailOverlayTop() { return kRfidStatusY; }

static int rfidInfoContentTop(bool withFeatureTitle) {
  int y = rfidDetailOverlayTop() + kRfidInfoHeaderH + 1 + 5;
  if (withFeatureTitle) {
    y += kRfidInfoTitleH + 4;
  }
  return y + kRfidInfoPanelPad;
}

static int rfidInfoContentBottom() { return rfidDetailBottom() - 6; }

static int rfidInfoOverlayLinesPerPage(bool withFeatureTitle) {
  const int panelTop = rfidInfoContentTop(withFeatureTitle) - kRfidInfoPanelPad;
  const int panelH = rfidInfoContentBottom() - panelTop;
  const int innerH = panelH - kRfidInfoPanelPad * 2;
  const int n = innerH / kRfidInfoLinePx;
  return n < 1 ? 1 : n;
}

static void rfidDrawInfoPill(int x, int y, int w, const char* label) {
  if (w < 28) {
    w = 28;
  }
  tft.fillRoundRect(x, y, w, RF_TAG_H, 7, UI_FG);
  tft.setTextColor(UI_ICON, UI_FG);
  tft.setCursor(x + 6, y + 3);
  tft.print(label);
}

static String rfidFitInfoTitle(const char* title) {
  if (!title || !title[0]) {
    return String();
  }
  String t = title;
  const int maxW = TFT_WIDTH - RF_PAD_X * 2;
  const bool needsEllipsis = tft.textWidth(t) > maxW;
  while (t.length() > 0 && tft.textWidth(needsEllipsis ? t + "..." : t) > maxW) {
    t.remove(t.length() - 1);
  }
  if (needsEllipsis && t.length() > 0) {
    t += "...";
  }
  return t;
}

static void rfidDrawInfoOverlay(const char* featureTitle, const char* body, int page, int pageCount,
                                int linesPerPage) {
  const int top = rfidDetailOverlayTop();
  const int bottom = rfidDetailBottom();
  const bool showTitle = featureTitle && featureTitle[0];

  tft.fillRect(0, top - 2, TFT_WIDTH, bottom - top + 2, TFT_BLACK);
  tft.drawFastHLine(0, 19, TFT_WIDTH, UI_LINE);

  tft.setTextFont(1);
  tft.setTextSize(1);

  const int headerY = top + 3;
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  tft.drawString("Info", RF_PAD_X, headerY);

  if (pageCount > 1) {
    char pageLabel[12];
    snprintf(pageLabel, sizeof(pageLabel), "%d/%d", page + 1, pageCount);
    const int pw = (int)tft.textWidth(pageLabel) + 14;
    rfidDrawInfoPill(TFT_WIDTH - RF_PAD_X - pw, headerY, pw, pageLabel);
  }

  int y = top + kRfidInfoHeaderH;
  tft.drawFastHLine(kRfidInfoBoxX, y, kRfidInfoBoxW, UI_LINE);
  y += 5;

  if (showTitle) {
    tft.setTextColor(UI_TEXT, FEATURE_BG);
    tft.drawString(rfidFitInfoTitle(featureTitle), RF_PAD_X, y);
    y += kRfidInfoTitleH;
    tft.drawFastHLine(kRfidInfoBoxX, y - 2, kRfidInfoBoxW, UI_LINE);
    y += 4;
  }

  const int panelY = y;
  const int panelH = bottom - panelY - 4;
  if (panelH > 8) {
    tft.drawRoundRect(kRfidInfoBoxX, panelY, kRfidInfoBoxW, panelH, 3, UI_LINE);
    if (panelH > 4) {
      tft.fillRect(kRfidInfoInnerX, panelY + 2, kRfidInfoInnerW, panelH - 4, UI_FG);
    }
  }

  const int textX = RF_PAD_X;
  const int textY = panelY + kRfidInfoPanelPad;
  const int textBottom = panelY + panelH - kRfidInfoPanelPad;
  const int maxLinesInPanel = (textBottom - textY) / kRfidInfoLinePx;
  const int linesToDraw = (linesPerPage < maxLinesInPanel) ? linesPerPage : maxLinesInPanel;

  rfidPrintWrappedPageBg(textX, textY, kRfidInfoTextW, body, kRfidInfoLinePx, UI_TEXT, UI_FG,
                         page * linesPerPage, linesToDraw);

  if (pageCount > 1 && panelH > 20) {
    tft.setTextColor(UI_DIM_TEXT, UI_FG);
    if (page > 0) {
      tft.setCursor(kRfidInfoInnerX + 4, panelY + panelH - 12);
      tft.print("< Prev");
    }
    if (page < pageCount - 1) {
      const char* nextHint = "Next >";
      const int nw = tft.textWidth(nextHint);
      tft.setCursor(kRfidInfoInnerX + kRfidInfoInnerW - nw - 4, panelY + panelH - 12);
      tft.print(nextHint);
    }
  }
}

static void rfidDynamicBand(int topY, const char* line1, const char* line2);
static void rfidTryShowInfo();
static void rfidWaitTwoBoxDismiss();
static void rfidRunToolbar(const char* title);
static void rfidDrawTextBoxes();
static void rfidResetUiState();
static void rfidPrint(const String& text, uint16_t color, bool extraSpace = false);
static void rfidDrawStatusLineIfChanged(int line, const String& text, uint16_t color);

/** Dim one-line caption for NFC Status (listen/progress); cleared in rfidFeatureSetup. */
static char s_rfidBandAux[72];

static void rfidFeatureSetup(const char* title) {
  applyThemeToPalette(settings().theme);
  rfidResetUiState();
  rfidClearBody(TFT_BLACK);
  drawStatusBar(readBatteryVoltage(), true);
  s_rfidBandAux[0] = '\0';
  rfidRunToolbar(title);
  rfidDrawTextBoxes();
  rfidRedrawNavChrome();
}

static void rfidSetDialogNavLabels(const char* primaryLabel) {
  setTouchNavLabels("Back", nullptr, primaryLabel, nullptr, nullptr);
  redrawTouchButtonBar();
}

static void rfidSetListenNavLabels(const char* actionLabel, bool withInfo = false) {
  setTouchNavLabels(nullptr, nullptr, actionLabel, nullptr, withInfo ? "Info" : nullptr);
  redrawTouchButtonBar();
}

static void rfidSetInfoOverlayNavLabels(int pageCount) {
  if (pageCount > 1) {
    setTouchNavLabels("Back", "Prev", "Back", "Next", nullptr);
  } else {
    setTouchNavLabels("Back", nullptr, "Back", nullptr, nullptr);
  }
  redrawTouchButtonBar();
}

static void rfidSetTimeoutNavLabels(bool withInfo) {
  setTouchNavLabels("Exit", nullptr, "Ready", nullptr, withInfo ? "Info" : nullptr);
  redrawTouchButtonBar();
}

static void rfidDrawShellFooter1(const char* actionLabel) {
  FeatureUI::layoutFooter1(s_rfFoot[0], actionLabel, FeatureUI::ButtonStyle::Secondary);
  if (actionLabel && actionLabel[0]) {
    strncpy(s_listenCenterLabel, actionLabel, sizeof(s_listenCenterLabel) - 1);
    s_listenCenterLabel[sizeof(s_listenCenterLabel) - 1] = '\0';
  } else {
    s_listenCenterLabel[0] = '\0';
  }
  if (featureHasTouchNavBar()) {
    rfidSetListenNavLabels(actionLabel, s_featureInfoAvailable);
  } else {
    FeatureUI::drawFooterBg();
    FeatureUI::drawButton(s_rfFoot[0]);
  }
}

static void rfidDrawShellFooter2(const char* primaryLabel, FeatureUI::ButtonStyle primaryStyle,
                                 bool primaryDisabled) {
  FeatureUI::layoutFooter2(s_rfFoot, "Back", FeatureUI::ButtonStyle::Secondary, primaryLabel,
                             primaryStyle, false, primaryDisabled);
  if (featureHasTouchNavBar()) {
    rfidSetDialogNavLabels(primaryLabel);
  } else {
    FeatureUI::drawFooterBg();
    FeatureUI::drawButton(s_rfFoot[0]);
    FeatureUI::drawButton(s_rfFoot[1]);
  }
}

static void rfidSetBandAux(const char* s) {
  if (!s || !s[0]) {
    s_rfidBandAux[0] = '\0';
    return;
  }
  strncpy(s_rfidBandAux, s, sizeof(s_rfidBandAux) - 1);
  s_rfidBandAux[sizeof(s_rfidBandAux) - 1] = '\0';
}

/** IR Record-style toolbar: UI_FG bar, title left, back icon. */
static void rfidRunToolbar(const char* title) {
  if (s_rfidUiDrawn) {
    return;
  }
  tft.fillRect(0, kRfidToolbarY, TFT_WIDTH, kRfidToolbarH, UI_FG);
  tft.drawBitmap(kRfidIconBackX, kRfidToolbarY, bitmap_icon_go_back, kRfidIconSize, kRfidIconSize,
                 UI_ICON);
  tft.setTextColor(UI_TEXT, UI_FG);
  tft.setTextSize(1);
  if (title && title[0]) {
    const int titleX = 35;
    const int maxTitleW = TFT_WIDTH - titleX - 8;
    String t = title;
    const bool needsEllipsis = tft.textWidth(t) > maxTitleW;
    while (t.length() > 0 && tft.textWidth(needsEllipsis ? t + "..." : t) > maxTitleW) {
      t.remove(t.length() - 1);
    }
    if (needsEllipsis) {
      t += "...";
    }
    tft.setCursor(titleX, kRfidToolbarY + 4);
    tft.print(t);
  }
  tft.drawFastHLine(0, 19, TFT_WIDTH, UI_LINE);
  tft.drawFastHLine(0, kRfidToolbarBottom, TFT_WIDTH, UI_LINE);
  s_rfidUiDrawn = true;
}

static void rfidUpdateToolbarTitle(const char* title) {
  s_rfidUiDrawn = false;
  rfidRunToolbar(title);
}

static void rfidPrintWrappedStepBg(int x, int y, int maxWidth, const char* text, int lineStepPx,
                                   uint16_t fg, uint16_t bg, int bottomY = TFT_HEIGHT) {
  String message = text ? text : "";
  int cursorY = y;
  bool clipped = false;

  while (message.length() > 0) {
    if (cursorY > bottomY - lineStepPx) {
      clipped = true;
      break;
    }

    int nl = message.indexOf('\n');
    String paragraph = (nl >= 0) ? message.substring(0, nl) : message;
    message = (nl >= 0) ? message.substring(nl + 1) : "";

    if (paragraph.length() == 0) {
      cursorY += lineStepPx;
      continue;
    }

    while (paragraph.length() > 0) {
      if (cursorY > bottomY - lineStepPx) {
        clipped = true;
        break;
      }

      int lineEnd = (int)paragraph.length();
      while (tft.textWidth(paragraph.substring(0, lineEnd)) > maxWidth && lineEnd > 1) {
        lineEnd--;
      }
      if (lineEnd < (int)paragraph.length()) {
        int lastSpace = paragraph.substring(0, lineEnd).lastIndexOf(' ');
        if (lastSpace > 0) {
          lineEnd = lastSpace;
        }
      }

      tft.setTextColor(fg, bg);
      tft.setCursor(x, cursorY);
      tft.print(paragraph.substring(0, lineEnd));
      paragraph = paragraph.substring(lineEnd);
      paragraph.trim();
      cursorY += lineStepPx;
    }
  }

  if (clipped && bottomY >= y + lineStepPx) {
    tft.setTextColor(UI_DIM_TEXT, bg);
    tft.setCursor(x, bottomY - lineStepPx);
    tft.print("...");
  }
}

static void rfidPrintWrappedStep(int x, int y, int maxWidth, const char* text, int lineStepPx) {
  rfidPrintWrappedStepBg(x, y, maxWidth, text, lineStepPx, UI_TEXT, FEATURE_BG);
}

static int rfidCountWrappedLines(int maxWidth, const char* text) {
  String message = text ? text : "";
  int total = 0;
  while (message.length() > 0) {
    int nl = message.indexOf('\n');
    String paragraph = (nl >= 0) ? message.substring(0, nl) : message;
    message = (nl >= 0) ? message.substring(nl + 1) : "";

    if (paragraph.length() == 0) {
      total++;
      continue;
    }

    while (paragraph.length() > 0) {
      int lineEnd = (int)paragraph.length();
      while (tft.textWidth(paragraph.substring(0, lineEnd)) > maxWidth && lineEnd > 1) {
        lineEnd--;
      }
      if (lineEnd < (int)paragraph.length()) {
        int lastSpace = paragraph.substring(0, lineEnd).lastIndexOf(' ');
        if (lastSpace > 0) {
          lineEnd = lastSpace;
        }
      }
      paragraph = paragraph.substring(lineEnd);
      paragraph.trim();
      total++;
    }
  }
  return total > 0 ? total : 1;
}

static void rfidPrintWrappedPageBg(int x, int y, int maxWidth, const char* text, int lineStepPx,
                                   uint16_t fg, uint16_t bg, int firstLine, int maxLines) {
  String message = text ? text : "";
  int lineNo = 0;
  int drawn = 0;
  while (message.length() > 0 && drawn < maxLines) {
    int nl = message.indexOf('\n');
    String paragraph = (nl >= 0) ? message.substring(0, nl) : message;
    message = (nl >= 0) ? message.substring(nl + 1) : "";

    if (paragraph.length() == 0) {
      if (lineNo >= firstLine) {
        drawn++;
      }
      lineNo++;
      continue;
    }

    while (paragraph.length() > 0 && drawn < maxLines) {
      int lineEnd = (int)paragraph.length();
      while (tft.textWidth(paragraph.substring(0, lineEnd)) > maxWidth && lineEnd > 1) {
        lineEnd--;
      }
      if (lineEnd < (int)paragraph.length()) {
        int lastSpace = paragraph.substring(0, lineEnd).lastIndexOf(' ');
        if (lastSpace > 0) {
          lineEnd = lastSpace;
        }
      }

      if (lineNo >= firstLine) {
        tft.setTextColor(fg, bg);
        tft.setCursor(x, y + drawn * lineStepPx);
        tft.print(paragraph.substring(0, lineEnd));
        drawn++;
      }
      paragraph = paragraph.substring(lineEnd);
      paragraph.trim();
      lineNo++;
    }
  }
}

static String rfidFitStatusText(const String& text) {
  const int maxWidth = TFT_WIDTH - 16;
  tft.setTextSize(1);
  if (tft.textWidth(text) <= maxWidth) {
    return text;
  }
  String out = text;
  while (out.length() > 1 && tft.textWidth(out + "...") > maxWidth) {
    out.remove(out.length() - 1);
  }
  if (out.length() > 0) {
    out += "...";
  }
  return out;
}

static constexpr int kRfidLogTextX = 10;
static constexpr int kRfidLogTextW = TFT_WIDTH - kRfidLogTextX * 2;

static String rfidFitLogText(const String& text) {
  tft.setTextSize(1);
  if (tft.textWidth(text) <= kRfidLogTextW) {
    return text;
  }
  String out = text;
  while (out.length() > 1 && tft.textWidth(out + "...") > kRfidLogTextW) {
    out.remove(out.length() - 1);
  }
  if (out.length() > 0) {
    out += "...";
  }
  return out;
}

static void rfidScrollLog() {
  for (int i = 0; i < kRfidMaxLogLines - 1; i++) {
    s_rfidLogBuffer[i] = s_rfidLogBuffer[i + 1];
    s_rfidLogColor[i] = s_rfidLogColor[i + 1];
  }
}

static int rfidLogAreaBottom() {
  if (s_rfidDetailBoxVisible) {
    return kRfidLogEndY;
  }
  const int logH = rfidDetailBottom() - kRfidLogBoxTop;
  return kRfidLogBoxTop + logH - 3;
}

static int rfidLogBoxDrawHeight() {
  if (s_rfidDetailBoxVisible) {
    return kRfidLogBoxH;
  }
  return rfidDetailBottom() - kRfidLogBoxTop;
}

static void rfidSetDetailBoxVisible(bool visible) {
  if (s_rfidDetailBoxVisible == visible) {
    return;
  }
  s_rfidDetailBoxVisible = visible;
  s_rfidBoxesDrawn = false;
}

static int rfidLogVisibleLines() {
  const int h = rfidLogAreaBottom() - kRfidLogStartY;
  if (h <= 0 || kRfidLineHeight <= 0) {
    return 1;
  }
  return h / kRfidLineHeight;
}

static void rfidRedrawActivityLog() {
  const int visible = rfidLogVisibleLines();
  const int logBottom = rfidLogAreaBottom();
  tft.fillRect(6, kRfidLogStartY, TFT_WIDTH - 12, logBottom - kRfidLogStartY, TFT_BLACK);
  if (visible <= 0 || s_rfidLogIndex <= 0) {
    return;
  }
  const int start = (s_rfidLogIndex > visible) ? (s_rfidLogIndex - visible) : 0;
  for (int row = 0; row < visible; row++) {
    const int bufIndex = start + row;
    if (bufIndex >= s_rfidLogIndex) {
      break;
    }
    if (s_rfidLogBuffer[bufIndex].length() == 0) {
      continue;
    }
    const int yPos = kRfidLogStartY + row * kRfidLineHeight;
    tft.setTextSize(1);
    tft.setTextColor(s_rfidLogColor[bufIndex], FEATURE_BG);
    tft.setCursor(kRfidLogTextX, yPos);
    tft.print(rfidFitLogText(s_rfidLogBuffer[bufIndex]));
  }
}

static void rfidAppendLogLine(const String& line, uint16_t color) {
  if (line.length() == 0) {
    return;
  }
  if (s_rfidLogIndex >= kRfidMaxLogLines) {
    rfidScrollLog();
    s_rfidLogIndex = kRfidMaxLogLines - 1;
  }
  s_rfidLogBuffer[s_rfidLogIndex] = rfidFitLogText(line);
  s_rfidLogColor[s_rfidLogIndex] = color;
  s_rfidLogIndex++;
}

static void rfidPrint(const String& text, uint16_t color, bool extraSpace) {
  tft.setTextSize(1);
  String remaining = text;
  while (remaining.length() > 0) {
    const int nl = remaining.indexOf('\n');
    if (nl >= 0) {
      rfidAppendLogLine(remaining.substring(0, nl), color);
      remaining = remaining.substring(nl + 1);
      continue;
    }
    if (tft.textWidth(remaining) <= kRfidLogTextW) {
      rfidAppendLogLine(remaining, color);
      break;
    }
    int end = (int)remaining.length();
    while (end > 1 && tft.textWidth(remaining.substring(0, end)) > kRfidLogTextW) {
      end--;
    }
    if (end < (int)remaining.length()) {
      const int sp = remaining.substring(0, end).lastIndexOf(' ');
      if (sp > 0) {
        end = sp;
      }
    }
    String line = remaining.substring(0, end);
    line.trim();
    remaining = remaining.substring(end);
    remaining.trim();
    if (line.length() == 0 && remaining.length() > 0) {
      line = rfidFitLogText(remaining);
      remaining = "";
    }
    rfidAppendLogLine(line, color);
  }
  if (extraSpace && s_rfidLogIndex < kRfidMaxLogLines) {
    s_rfidLogBuffer[s_rfidLogIndex] = "";
    s_rfidLogColor[s_rfidLogIndex] = UI_TEXT;
    s_rfidLogIndex++;
  }
  rfidRedrawActivityLog();
}

static void rfidDrawStatusLine(int line, const String& text, uint16_t color) {
  const int y = kRfidStatusTextY + line * kRfidLineHeight;
  const String fitted = rfidFitStatusText(text);
  tft.fillRect(8, y, TFT_WIDTH - 16, kRfidLineHeight, TFT_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(color, FEATURE_BG);
  tft.setCursor(8, y);
  tft.print(fitted);
}

static void rfidDrawStatusLineIfChanged(int line, const String& text, uint16_t color) {
  if (line < 0 || line >= kRfidStatusLineCount) {
    return;
  }
  if (s_rfidStatusLineText[line] == text && s_rfidStatusLineColor[line] == color) {
    return;
  }
  s_rfidStatusLineText[line] = text;
  s_rfidStatusLineColor[line] = color;
  rfidDrawStatusLine(line, text, color);
}

/** Repaint NFC Status lines after overlay/box chrome cleared the framebuffer. */
static void rfidRepaintStatusFromCache() {
  for (int i = 0; i < kRfidStatusLineCount; i++) {
    if (s_rfidStatusLineText[i].length() > 0) {
      rfidDrawStatusLine(i, s_rfidStatusLineText[i], s_rfidStatusLineColor[i]);
    }
  }
}

static void rfidDrawTextBoxes() {
  const int detailBottom = rfidDetailBottom();
  const int detailTop = rfidEffectiveDetailTop();
  const int logH = rfidLogBoxDrawHeight();
  tft.fillRect(0, kRfidStatusY - 2, TFT_WIDTH, detailBottom - kRfidStatusY + 2, TFT_BLACK);
  tft.drawFastHLine(0, 19, TFT_WIDTH, UI_LINE);
  tft.drawRoundRect(4, kRfidLogBoxTop, TFT_WIDTH - 8, logH, 3, UI_LINE);
  tft.setTextSize(1);
  tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
  tft.drawString("NFC Status", 8, kRfidStatusY + 3);
  tft.drawString("Activity", 8, kRfidLogBoxTop + 3);
  if (s_rfidDetailBoxVisible) {
    const int detailH = detailBottom - detailTop;
    if (detailH > 8) {
      tft.drawRoundRect(4, detailTop, TFT_WIDTH - 8, detailH, 3, UI_LINE);
    }
    tft.drawString("Tag Details", 8, detailTop + 3);
  } else {
    const int innerH = logH - kRfidBoxHeaderH - 2;
    if (innerH > 0) {
      tft.fillRect(6, kRfidLogBoxTop + kRfidBoxHeaderH, TFT_WIDTH - 12, innerH, TFT_BLACK);
    }
  }
  s_rfidBoxesDrawn = true;
}

static void rfidDrawStaticStatusLines() {
  if (s_rfidStatusStaticDrawn) {
    return;
  }
  rfidDrawStatusLineIfChanged(4, "Protocol: ISO14443A", UI_DIM_TEXT);
  if (s_pn532VerStr[0] != '\0') {
    rfidDrawStatusLineIfChanged(5, String("Reader: ") + s_pn532VerStr, UI_DIM_TEXT);
  } else {
    rfidDrawStatusLineIfChanged(5, "Reader: PN532", UI_DIM_TEXT);
  }
  s_rfidStatusStaticDrawn = true;
}

static void rfidResetUiState() {
  s_rfidUiDrawn = false;
  s_rfidBoxesDrawn = false;
  s_rfidStatusStaticDrawn = false;
  s_rfidDetailBoxVisible = false;
  s_featureInfoAvailable = false;
  s_featureInfoTitle[0] = '\0';
  s_featureInfoBody[0] = '\0';
  s_listenCenterLabel[0] = '\0';
  s_rfidLogIndex = 0;
  for (int i = 0; i < kRfidMaxLogLines; i++) {
    s_rfidLogBuffer[i] = "";
    s_rfidLogColor[i] = 0;
  }
  for (int i = 0; i < kRfidStatusLineCount; i++) {
    s_rfidStatusLineText[i] = "";
    s_rfidStatusLineColor[i] = 0;
  }
}

static char s_dynPrev1[72];
static char s_dynPrev2[72];
static char s_dynPrevAux[72];
static char s_dynPrevPill[16];
static char s_dynPillLabel[16] = "LIVE";
static uint16_t s_dynPillColor = UI_WARN;

static unsigned s_listenSec = 0xFFFFFFFFu;
static uint8_t s_listenSpin = 0;
static unsigned long s_listenSpinMs = 0;

static void rfidListenShellReset() {
  s_listenSec = 0xFFFFFFFFu;
  s_listenSpin = 0;
  s_listenSpinMs = 0;
}

static void rfidDynClearPrev() {
  s_dynPrev1[0] = '\0';
  s_dynPrev2[0] = '\0';
  s_dynPrevAux[0] = '\0';
  s_dynPrevPill[0] = '\0';
}

static void rfidSetDynamicPill(const char* label, uint16_t color) {
  if (!label) {
    return;
  }
  strncpy(s_dynPillLabel, label, sizeof(s_dynPillLabel) - 1);
  s_dynPillLabel[sizeof(s_dynPillLabel) - 1] = '\0';
  s_dynPillColor = color;
}

static void rfidSetFeatureInfo(const char* title, const char* body) {
  if (title && title[0]) {
    strncpy(s_featureInfoTitle, title, sizeof(s_featureInfoTitle) - 1);
    s_featureInfoTitle[sizeof(s_featureInfoTitle) - 1] = '\0';
  }
  if (!body) {
    body = "";
  }
  strncpy(s_featureInfoBody, body, sizeof(s_featureInfoBody) - 1);
  s_featureInfoBody[sizeof(s_featureInfoBody) - 1] = '\0';
  s_featureInfoAvailable = s_featureInfoBody[0] != '\0';
}

static int rfidInfoPanelPageCount(const char* body) {
  return rfidInfoPanelPageCountForLines(body, rfidDetailLinesPerPage());
}

static bool rfidDetailTagNeedsPill(const char* tagLabel) {
  if (!tagLabel || !tagLabel[0]) {
    return false;
  }
  return strcmp(tagLabel, "INFO") != 0 && strcmp(tagLabel, "PROGRESS") != 0 &&
         strcmp(tagLabel, "SCAN") != 0 && strcmp(tagLabel, "RESULT") != 0;
}

static void rfidDrawInfoPanel(const char* tagLabel, const char* body, int page, int pageCount,
                              int linesPerPage) {
  const int detailBottom = rfidDetailBottom();
  const int detailTop = rfidEffectiveDetailTop();
  const int bodyTop = rfidDetailBodyTop();
  tft.fillRect(5, detailTop + kRfidBoxHeaderH, TFT_WIDTH - 10, detailBottom - detailTop - kRfidBoxHeaderH - 1,
               TFT_BLACK);
  tft.setTextFont(1);
  const int tagTop = detailTop + kRfidBoxHeaderH + 2;
  int textTop = bodyTop;
  if (pageCount > 1) {
    tft.fillRoundRect(kRfidDetailPadX, tagTop, 62, RF_TAG_H, 7, UI_FG);
    tft.setTextColor(UI_ICON, UI_FG);
    tft.setCursor(kRfidDetailPadX + 6, tagTop + 3);
    tft.printf("%d/%d", page + 1, pageCount);
    textTop = tagTop + RF_TAG_H + RF_TAG_GAP;
  } else if (rfidDetailTagNeedsPill(tagLabel)) {
    int pillW = (int)tft.textWidth(tagLabel) + 14;
    if (pillW < 48) {
      pillW = 48;
    }
    tft.fillRoundRect(kRfidDetailPadX, tagTop, pillW, RF_TAG_H, 7, UI_FG);
    tft.setTextColor(UI_ICON, UI_FG);
    tft.setCursor(kRfidDetailPadX + 6, tagTop + 3);
    tft.print(tagLabel);
    textTop = tagTop + RF_TAG_H + RF_TAG_GAP;
  }
  rfidPrintWrappedPageBg(kRfidDetailPadX, textTop, kRfidDetailInnerW, body, kRfidLineHeight, UI_TEXT,
                         TFT_BLACK, page * linesPerPage, linesPerPage);
}

/* Progress shows on status line 3 only. It must NOT overwrite
 * s_featureInfoBody: the Info nav button has to keep showing the
 * feature's real info, not the last progress line. */
static void rfidRefreshInfoPanel(const char* tagLabel, const char* body) {
  (void)tagLabel;
  if (!body || !body[0]) return;
  String first = body;
  const int nl = first.indexOf('\n');
  if (nl >= 0) first = first.substring(0, nl);
  rfidDrawStatusLineIfChanged(3, first, UI_DIM_TEXT);
}

static void rfidDrawHint(bool twoActions, int padX = RF_PAD_X) {
  if (featureHasTouchNavBar()) {
    return;
  }
  const int hintY = rfidHintY();
  tft.fillRect(0, hintY - 3, TFT_WIDTH, 17, FEATURE_BG);
  tft.setTextFont(1);
  tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
  tft.setCursor(padX, hintY);
  tft.print(twoActions ? "LEFT: Back   SELECT: action" : "LEFT / SELECT: close");
}

static void rfidDynamicBand(int topY, const char* line1, const char* line2) {
  (void)topY;
  const char* l1 = line1 ? line1 : "";
  const char* l2 = line2 ? line2 : "";
  if (strcmp(s_dynPrev1, l1) == 0 && strcmp(s_dynPrev2, l2) == 0 &&
      strcmp(s_dynPrevAux, s_rfidBandAux) == 0 && strcmp(s_dynPrevPill, s_dynPillLabel) == 0) {
    return;
  }

  rfidDrawStaticStatusLines();
  const String modeLine = String("Mode: ") + s_dynPillLabel;
  rfidDrawStatusLineIfChanged(0, modeLine, s_dynPillColor);
  rfidDrawStatusLineIfChanged(1, l1, UI_TEXT);
  rfidDrawStatusLineIfChanged(2, l2, UI_DIM_TEXT);
  if (s_rfidBandAux[0]) {
    rfidDrawStatusLineIfChanged(3, s_rfidBandAux, UI_DIM_TEXT);
  }

  strncpy(s_dynPrev1, l1, sizeof(s_dynPrev1) - 1);
  s_dynPrev1[sizeof(s_dynPrev1) - 1] = '\0';
  strncpy(s_dynPrev2, l2, sizeof(s_dynPrev2) - 1);
  s_dynPrev2[sizeof(s_dynPrev2) - 1] = '\0';
  strncpy(s_dynPrevAux, s_rfidBandAux, sizeof(s_dynPrevAux) - 1);
  s_dynPrevAux[sizeof(s_dynPrevAux) - 1] = '\0';
  strncpy(s_dynPrevPill, s_dynPillLabel, sizeof(s_dynPrevPill) - 1);
  s_dynPrevPill[sizeof(s_dynPrevPill) - 1] = '\0';
}

static void rfidRedrawListenChrome() {
  rfidSetDetailBoxVisible(false);
  rfidDrawTextBoxes();
  rfidRepaintStatusFromCache();
  rfidRedrawActivityLog();
  if (featureHasTouchNavBar() && s_listenCenterLabel[0]) {
    rfidSetListenNavLabels(s_listenCenterLabel, s_featureInfoAvailable);
  }
}

/** Wait for Exit on 2-box chrome; feature info stays on Info nav. */
static void rfidWaitTwoBoxDismiss() {
  rfidSetDetailBoxVisible(false);
  rfidDrawShellFooter1("Exit");
  rfidDrawTextBoxes();
  rfidRepaintStatusFromCache();
  rfidRedrawActivityLog();
  if (featureHasTouchNavBar()) {
    rfidSetListenNavLabels("Exit", s_featureInfoAvailable);
  }

  for (;;) {
    if (rfidPumpSessionUi()) {
      return;
    }
    rfidTryShowInfo();
    if (rfidPollFooter(s_rfFoot, 1, false) != RfidUiEvt::None) {
      return;
    }
    delay(8);
  }
}

/** Timeout dismiss: Exit leaves, Ready retries. @return true when Ready pressed. */
static bool rfidWaitTimeoutDismiss() {
  rfidSetDetailBoxVisible(false);
  FeatureUI::layoutFooter2(s_rfFoot, "Exit", FeatureUI::ButtonStyle::Secondary, "Ready",
                           FeatureUI::ButtonStyle::Primary, false, false);
  rfidDrawTextBoxes();
  rfidRepaintStatusFromCache();
  rfidRedrawActivityLog();
  if (featureHasTouchNavBar()) {
    rfidSetTimeoutNavLabels(s_featureInfoAvailable);
  } else {
    FeatureUI::drawFooterBg();
    FeatureUI::drawButton(s_rfFoot[0]);
    FeatureUI::drawButton(s_rfFoot[1]);
  }

  for (;;) {
    if (rfidPumpSessionUi()) {
      return false;
    }
    rfidTryShowInfo();
    RfidUiEvt e = rfidPollFooter(s_rfFoot, 2, true);
    if (e == RfidUiEvt::Primary) {
      return true;
    }
    if (e == RfidUiEvt::Back) {
      return false;
    }
    delay(8);
  }
}

/** Timeout — stay on 2-box chrome; feature info on Info nav. @return true to retry. */
static bool rfidDismissTimeoutPanel(const char* statusLine, const char* message) {
  rfidSetDynamicPill("WARN", UI_WARN);
  rfidSetBandAux(nullptr);
  rfidDynClearPrev();
  rfidDynamicBand(0, statusLine, "No tag detected");

  String logLine = message;
  const int nl = logLine.indexOf('\n');
  if (nl >= 0) {
    logLine = logLine.substring(0, nl);
  }
  rfidPrint(String("[!] ") + logLine, UI_WARN, false);
  return rfidWaitTimeoutDismiss();
}

static void rfidShowInfoPanel() {
  const bool showTitle = s_featureInfoTitle[0] != '\0';
  const int linesPerPage = rfidInfoOverlayLinesPerPage(showTitle);
  const int pageCount = rfidInfoPanelPageCountForLines(s_featureInfoBody, linesPerPage);
  int page = 0;
  bool redraw = false;
  rfidSetInfoOverlayNavLabels(pageCount);
  rfidDrawInfoOverlay(s_featureInfoTitle, s_featureInfoBody, page, pageCount, linesPerPage);

  for (;;) {
    if (rfidPumpSessionUi()) {
      rfidRedrawListenChrome();
      return;
    }
    if (redraw) {
      rfidDrawInfoOverlay(s_featureInfoTitle, s_featureInfoBody, page, pageCount, linesPerPage);
      redraw = false;
    }

    if (isButtonPressed(BTN_LEFT)) {
      rfidReleaseNavButtons();
      break;
    }
    if (pageCount == 1 && isButtonPressed(BTN_SELECT)) {
      rfidReleaseNavButtons();
      break;
    }
    if (pageCount > 1 && isButtonPressed(BTN_UP) && page < pageCount - 1) {
      rfidReleaseNavButtons();
      page++;
      redraw = true;
      continue;
    }
    if (pageCount > 1 && isButtonPressed(BTN_DOWN) && page > 0) {
      rfidReleaseNavButtons();
      page--;
      redraw = true;
      continue;
    }

    if (featureHasTouchNavBar()) {
      if (isTouchNavButtonPressedEdge(BTN_LEFT) || isTouchNavButtonPressedEdge(BTN_SELECT)) {
        rfidReleaseNavButtons();
        break;
      }
      if (pageCount > 1 && isTouchNavButtonPressedEdge(BTN_UP) && page < pageCount - 1) {
        rfidReleaseNavButtons();
        page++;
        redraw = true;
        continue;
      }
      if (pageCount > 1 && isTouchNavButtonPressedEdge(BTN_DOWN) && page > 0) {
        rfidReleaseNavButtons();
        page--;
        redraw = true;
        continue;
      }
    }

    delay(8);
  }

  rfidRedrawListenChrome();
}

static void rfidTryShowInfo() {
  if (!s_featureInfoAvailable || !s_featureInfoBody[0]) {
    return;
  }

  bool open = false;
  if (featureHasTouchNavBar()) {
    if (isTouchNavButtonPressedEdge(BTN_RIGHT)) {
      rfidReleaseNavButtons();
      open = true;
    }
  } else if (isButtonPressed(BTN_RIGHT)) {
    rfidReleaseNavButtons();
    open = true;
  }
  if (!open) {
    return;
  }

  rfidShowInfoPanel();
}

static void rfidListenTick(const char* statusLine, unsigned long t0) {
  const char* spin = "|/-\\";
  unsigned sec = (unsigned)((millis() - t0) / 1000UL);
  char detail[40];
  if (sec != s_listenSec) {
    s_listenSec = sec;
    snprintf(detail, sizeof(detail), "%u s", sec);
  } else {
    if (millis() - s_listenSpinMs > 320) {
      s_listenSpin = (uint8_t)((s_listenSpin + 1) % 4);
      s_listenSpinMs = millis();
    }
    snprintf(detail, sizeof(detail), "%u s  %c", sec, spin[s_listenSpin]);
  }
  rfidDynamicBand(0, statusLine, detail);
}

/** Full chrome once — listening: NFC Status + Activity (info via nav button). */
static void rfidShellListen(const char* title, const char* footerLabel, const char* infoBody) {
  rfidListenShellReset();
  rfidDynClearPrev();
  rfidSetDynamicPill("SCAN", UI_WARN);
  rfidFeatureSetup(title);
  rfidSetDetailBoxVisible(false);
  const char* sub = (s_pn532VerStr[0] != '\0') ? s_pn532VerStr : nullptr;
  rfidSetBandAux(sub);
  const char* info = (infoBody && infoBody[0]) ? infoBody : "Waiting for tag...";
  rfidSetFeatureInfo(title, info);
  rfidDrawShellFooter1(footerLabel);
  rfidDrawHint(false);
  rfidDrawStaticStatusLines();
  rfidDynamicBand(0, "Ready", "");
  rfidPrint("[*] Waiting for tag...", UI_DIM_TEXT, false);
}

/** Full chrome once — progress: NFC Status + Activity (info via nav button). */
static void rfidShellProgress(const char* mainTitle, const char* stepLine, const char* footerLabel,
                              const char* infoBody = nullptr) {
  rfidListenShellReset();
  rfidDynClearPrev();
  rfidSetDynamicPill("WORK", UI_OK);
  rfidFeatureSetup(mainTitle);
  rfidSetDetailBoxVisible(false);
  rfidDrawTextBoxes();
  rfidSetBandAux(stepLine);
  const char* info = (infoBody && infoBody[0]) ? infoBody : stepLine;
  rfidSetFeatureInfo(mainTitle, info);
  rfidDrawShellFooter1(footerLabel);
  rfidDrawHint(false);
  rfidDrawStaticStatusLines();
  rfidDynamicBand(0, stepLine, "");
  rfidPrint(String("[!] ") + stepLine, UI_TEXT, false);
  rfidRedrawNavChrome();
}

/** Switch listen → progress without wiping chrome or activity log. */
static void rfidTransitionToProgress(const char* title, const char* stepLine, const char* footerLabel,
                                     const char* infoBody) {
  (void)infoBody;
  if (title && title[0]) {
    rfidUpdateToolbarTitle(title);
  }
  rfidListenShellReset();
  rfidDynClearPrev();
  rfidSetDynamicPill("WORK", UI_OK);
  rfidSetDetailBoxVisible(false);
  rfidSetBandAux(stepLine);
  rfidDrawShellFooter1(footerLabel);
  rfidDrawTextBoxes();
  rfidDrawStaticStatusLines();
  rfidDynamicBand(0, stepLine, "");
  rfidPrint(String("[!] ") + stepLine, UI_TEXT, false);
}

static void rfidLayoutFull(const char* title, const char* subtitleOrNull, const char* body,
                           bool twoButtons, const char* primaryLabel,
                           FeatureUI::ButtonStyle primaryStyle, bool primaryDisabled) {
  applyThemeToPalette(settings().theme);
  rfidResetUiState();
  rfidClearBody(TFT_BLACK);
  drawStatusBar(readBatteryVoltage(), true);
  s_rfidBandAux[0] = '\0';
  rfidRunToolbar(title);

  const int boxY = kRfidStatusY;
  const int boxBottom = rfidDetailBottom();
  const int boxH = boxBottom - boxY;
  if (boxH > 12) {
    tft.drawRoundRect(4, boxY, TFT_WIDTH - 8, boxH, 3, UI_LINE);
    tft.setTextSize(1);
    tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
    tft.drawString("Details", 8, boxY + 3);
    const int innerX = kRfidDetailPadX;
    const int innerW = kRfidDetailInnerW;
    const bool hasSub = subtitleOrNull && subtitleOrNull[0];
    int tagTop = boxY + kRfidBoxHeaderH + 4;
    int bodyTop = tagTop + RF_TAG_H + RF_TAG_GAP;
    if (hasSub) {
      tft.setTextFont(1);
      tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
      String sub = subtitleOrNull;
      const bool wasLong = tft.textWidth(sub) > innerW;
      while (sub.length() > 0 && tft.textWidth(wasLong ? sub + "..." : sub) > innerW) {
        sub.remove(sub.length() - 1);
      }
      if (wasLong) {
        sub += "...";
      }
      tft.setCursor(innerX, boxY + kRfidBoxHeaderH + 2);
      tft.print(sub);
      tagTop = boxY + kRfidBoxHeaderH + 16;
      bodyTop = tagTop + RF_TAG_H + RF_TAG_GAP;
    }
    const char* tag = (primaryStyle == FeatureUI::ButtonStyle::Danger) ? "CAUTION" : "DETAILS";
    tft.setTextFont(1);
    tft.fillRoundRect(innerX, tagTop, 52, RF_TAG_H, 7, UI_FG);
    tft.setTextColor(UI_ICON, UI_FG);
    tft.setCursor(innerX + 6, tagTop + 3);
    tft.print(tag);
    rfidPrintWrappedStepBg(innerX, bodyTop, innerW, body, RF_BODY_LINE_PX, UI_TEXT, TFT_BLACK,
                           boxBottom - 4);
  }

  rfidRedrawNavChrome();

  if (twoButtons && primaryLabel) {
    rfidDrawShellFooter2(primaryLabel, primaryStyle, primaryDisabled);
    rfidDrawHint(true);
  } else {
    rfidDrawShellFooter1("Back");
    rfidDrawHint(false);
  }
}

static bool rfidSubtitleIsFailure(const char* sub) {
  if (!sub || !sub[0]) {
    return false;
  }
  return strstr(sub, "fail") || strstr(sub, "Fail") || strstr(sub, "Timeout") ||
         strstr(sub, "Skipped") || strstr(sub, "No tag") || strstr(sub, "Unsupported") ||
         strstr(sub, "Aborted") || strstr(sub, "Stopped") || strstr(sub, "No write") ||
         strstr(sub, "lost") || strstr(sub, "Lost") || strstr(sub, "Incomplete");
}

/** Result dismiss: Exit only on success; Exit + Ready when failed. */
static void rfidWaitResultDismiss(bool offerRetry) {
  if (offerRetry) {
    if (rfidWaitTimeoutDismiss()) {
      s_rfidRetrySession = true;
    }
    return;
  }
  rfidWaitTwoBoxDismiss();
}

static void rfidPresentResult(const char* title, const char* sub, const char* body,
                              const char* detailTag = "RESULT", const char* pillLabel = nullptr) {
  (void)detailTag;
  if (!s_rfidBoxesDrawn) {
    rfidFeatureSetup(title ? title : "RFID");
  } else if (title && title[0]) {
    rfidUpdateToolbarTitle(title);
  }

  rfidListenShellReset();
  rfidDynClearPrev();

  const bool failed = rfidSubtitleIsFailure(sub);
  soundPlay(failed ? SoundFx::Error : SoundFx::Success); // Mark 1.29 all RFID results
  if (pillLabel && pillLabel[0]) {
    rfidSetDynamicPill(pillLabel, failed ? UI_WARN : UI_OK);
  } else {
    rfidSetDynamicPill(failed ? "WARN" : "DONE", failed ? UI_WARN : UI_OK);
  }
  rfidSetBandAux(nullptr);
  rfidDrawStaticStatusLines();
  rfidDynamicBand(0, title ? title : "Done", sub && sub[0] ? sub : "Complete");
  if (sub && sub[0]) {
    rfidPrint(String("[") + (failed ? "!" : "+") + "] " + sub, failed ? UI_WARN : UI_OK, false);
  }
  if (body && body[0]) {
    String remaining = body;
    int lines = 0;
    while (remaining.length() > 0 && lines < 8) {
      const int nl = remaining.indexOf('\n');
      String line = (nl >= 0) ? remaining.substring(0, nl) : remaining;
      remaining = (nl >= 0) ? remaining.substring(nl + 1) : "";
      line.trim();
      if (line.length() > 0) {
        rfidPrint(line, failed ? UI_WARN : UI_TEXT, false);
        lines++;
      }
    }
  }
  rfidWaitResultDismiss(failed);
}

static void rfidResultAndDismiss(const char* title, const char* sub, const char* body) {
  rfidPresentResult(title, sub, body);
}

/** @return true = primary (right) action, false = back */
static bool rfidRunTwoButtonDialog(const char* title, const char* sub, const char* body,
                                   const char* primaryLabel, FeatureUI::ButtonStyle primaryStyle) {
  rfidLayoutFull(title, sub, body, true, primaryLabel, primaryStyle, false);
  for (;;) {
    if (rfidPumpSessionUi()) {
      return false;
    }
    RfidUiEvt e = rfidPollFooter(s_rfFoot, 2, true);
    if (e == RfidUiEvt::Back) {
      return false;
    }
    if (e == RfidUiEvt::Primary) {
      return true;
    }
    delay(8);
  }
}

/** 2-box confirm: Back cancels, primary continues. */
static bool rfidRunTwoBoxConfirm(const char* title, const char* statusLine, const char* statusDetail,
                                 const char* activityMsg, const char* infoBody,
                                 const char* primaryLabel) {
  rfidListenShellReset();
  rfidDynClearPrev();
  rfidSetDynamicPill("READY", UI_OK);
  rfidFeatureSetup(title);
  rfidSetDetailBoxVisible(false);
  rfidSetFeatureInfo(title, infoBody ? infoBody : statusLine);
  rfidSetBandAux(nullptr);
  rfidDynamicBand(0, statusLine, statusDetail ? statusDetail : "");
  if (activityMsg && activityMsg[0]) {
    rfidPrint(activityMsg, UI_TEXT, false);
  }
  rfidDrawShellFooter2(primaryLabel, FeatureUI::ButtonStyle::Primary, false);
  rfidDrawHint(true);

  for (;;) {
    if (rfidPumpSessionUi()) {
      return false;
    }
    rfidTryShowInfo();
    RfidUiEvt e = rfidPollFooter(s_rfFoot, 2, true);
    if (e == RfidUiEvt::Back) {
      return false;
    }
    if (e == RfidUiEvt::Primary) {
      return true;
    }
    delay(8);
  }
}

static bool rfidPollListenUi() {
  if (rfidPumpSessionUi()) {
    return true;
  }
  rfidTryShowInfo();
  return rfidPollFooter(s_rfFoot, 1, false) != RfidUiEvt::None;
}

static bool rfidPollCancel() {
  return rfidPollListenUi();
}

static bool tryMagicBackdoor() {
  // Gen1 unlock is a two-command sequence (0x40 then 0x43); the old
  // loop returned after the first ACK and never unlocked the card.
  // Send both unconditionally; success is the second command's ACK
  // (the first reply is a bare NAK/ACK frame some PN532 paths
  // report as failure even on a genuine Gen1 card).
  uint8_t commands[][2] = {{0x40, 0x00}, {0x43, 0x00}};
  uint8_t response[32];
  uint8_t responseLength = 32;
  (void)s_nfc.inDataExchange(commands[0], sizeof(commands[0]), response, &responseLength);
  responseLength = 32;
  return s_nfc.inDataExchange(commands[1], sizeof(commands[1]), response, &responseLength);
}

/** True if the same ISO14443A tag is still on the coil (short poll). */
static bool rfidTagStillPresent(const uint8_t* uid, uint8_t uidLen) {
  uint8_t uidNow[7] = {0};
  uint8_t lenNow = 0;
  if (!s_nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uidNow, &lenNow, 250)) {
    return false;
  }
  if (lenNow != uidLen) {
    return false;
  }
  return memcmp(uid, uidNow, uidLen) == 0;
}

static bool rfidDumpTagLost(const uint8_t* uid, uint8_t uidLen, unsigned blockOrPage) {
  if (rfidTagStillPresent(uid, uidLen)) {
    return false;
  }
  rfidRestoreBus();
  char body[160];
  snprintf(body, sizeof(body),
           "Tag left the field during dump\n(at block/page %u).\n\n"
           "Keep the tag on the coil until reading finishes.",
           blockOrPage);
  rfidResultAndDismiss("Dump", "Tag lost", body);
  return true;
}

static CardType detectCardType(uint8_t* uid, uint8_t uidLength) {
  if (uidLength != 4 && uidLength != 7) {
    return UNKNOWN;
  }
  // Mark 1.31: SAK/ATQA from the detection frame classify instantly;
  // the old path ran Classic auth + re-select + UL read + GET_VERSION
  // + DESFire probe on every tag (seconds, and failed auth can halt
  // UL/NTAG). Slow probes below only when SAK is inconclusive.
  {
    const uint8_t sak = s_nfc.lastSak();
    const uint16_t atqa = s_nfc.lastAtqa();
    if (sak == 0x08 || sak == 0x09 || sak == 0x18) return MIFARE_CLASSIC;
    if (sak == 0x20) return MIFARE_DESFIRE;
    if (sak == 0x00 && atqa == 0x0044) {
      uint8_t cmd[] = {0x60}; // GET_VERSION distinguishes NTAG
      uint8_t response[32];
      uint8_t responseLength = 32;
      if (s_nfc.inDataExchange(cmd, sizeof(cmd), response, &responseLength) &&
          responseLength >= 8 && response[0] == 0x00 && response[1] == 0x04) {
        return NTAG;
      }
      return MIFARE_ULTRALIGHT;
    }
  }
  uint8_t keyA[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
  if (uidLength == 4 && s_nfc.mifareclassic_AuthenticateBlock(uid, uidLength, 0, 0, keyA)) {
    return MIFARE_CLASSIC;
  }
  // Mark 1.24: failed Classic auth can halt UL/NTAG; re-select first.
  { uint8_t u2[7] = {0}; uint8_t l2 = 0;
    if (s_nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, u2, &l2, 400) && l2 == uidLength)
      memcpy(uid, u2, uidLength); }
  uint8_t data[16];
  if (s_nfc.mifareultralight_ReadPage(4, data)) {
    uint8_t cmd[] = {0x60};
    uint8_t response[32];
    uint8_t responseLength = 32;
    if (s_nfc.inDataExchange(cmd, sizeof(cmd), response, &responseLength) &&
        responseLength >= 8) {
      if (response[0] == 0x00 && response[1] == 0x04) {
        return NTAG;
      }
    }
    return MIFARE_ULTRALIGHT;
  }
  uint8_t cmd[] = {0x5A, 0x00, 0x00, 0x00};
  uint8_t response[32];
  uint8_t responseLength = 32;
  if (s_nfc.inDataExchange(cmd, sizeof(cmd), response, &responseLength) && responseLength > 0) {
    return MIFARE_DESFIRE;
  }
  return UNKNOWN;
}

static const char* cardTypeStr(CardType t) {
  switch (t) {
    case MIFARE_CLASSIC:
      return "MIFARE Classic";
    case MIFARE_ULTRALIGHT:
      return "Ultralight";
    case NTAG:
      return "NTAG";
    case MIFARE_DESFIRE:
      return "DESFire";
    default:
      return "Unknown";
  }
}

/* Classic size from SAK: 0x09 Mini (5 sectors/20 blocks), 0x08 1K
 * (16/64), 0x18 4K (40/256). Unknown SAK assumes 1K. */
static int rfidClassicSectors(uint8_t sak) {
  if (sak == 0x09) return 5;
  if (sak == 0x18) return 40;
  return 16;
}
static int rfidClassicBlocks(uint8_t sak) {
  if (sak == 0x09) return 20;
  if (sak == 0x18) return 256;
  return 64;
}
/* First block of a Classic sector (4K: sectors 32-39 are 16 blocks). */
static int rfidClassicSectorFirstBlock(int sector) {
  return (sector < 32) ? sector * 4 : 128 + (sector - 32) * 16;
}
static int rfidClassicBlockSector(int block) {
  return (block < 128) ? block / 4 : 32 + (block - 128) / 16;
}
/* Exclusive end page of NTAG user memory via GET_VERSION storage
 * byte: 213 -> 40, 215 -> 130, 216 -> 226. Returns 0 if the size
 * could not be read (caller must label the result truncated). */
static int rfidNtagUserEndPage() {
  uint8_t cmd[] = {0x60};
  uint8_t response[32];
  uint8_t responseLength = 32;
  if (!s_nfc.inDataExchange(cmd, sizeof(cmd), response, &responseLength) ||
      responseLength < 8) {
    return 0;
  }
  switch (response[6]) {
    case 0x0F: return 40;  // NTAG213
    case 0x11: return 130; // NTAG215
    case 0x13: return 226; // NTAG216
    default: return 0;
  }
}

static void uidToHex(char* out, size_t outLen, uint8_t* uid, uint8_t uidLen) {
  size_t pos = 0;
  out[0] = '\0';
  for (uint8_t i = 0; i < uidLen && i < 7u && pos + 3 < outLen; i++) {
    pos += (size_t)snprintf(out + pos, outLen - pos, "%02X", uid[i]);
  }
}

static void formatClassicBlock0(char* out, size_t outLen, const uint8_t* d) {
  snprintf(out, outLen,
           "Sector 0 block 0 (read with key A = FF FF FF FF FF FF):\n"
           "%02X %02X %02X %02X %02X %02X %02X %02X\n"
           "%02X %02X %02X %02X %02X %02X %02X %02X",
           d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7], d[8], d[9], d[10], d[11], d[12], d[13],
           d[14], d[15]);
}

namespace RfidNfc {

bool begin() {
  // Mark 1.31: probe capped ~700ms with spinner + cancel (was 5
  // attempts x begin/FW/delays = multi-second freeze + repeated
  // warning even with the switch correct). Cached hwOk re-entry is
  // a single firmware verify. Short ACK timeout while probing.
  const bool wasOk = s_hwOk;
  s_hwOk = false;
  s_probeCancelled = false;
#if defined(BOARD_NM_CYD_C5)
  rfidI2cBusClear();
  Wire.begin(9, 8);
  Wire.setClock(100000);
  Wire.setTimeOut(100);
  Wire.beginTransmission(0x24);
  (void)Wire.endTransmission();
#endif
  s_nfc.setAckTimeout(150);
  uint32_t ver = 0;
  if (wasOk) { // single FW verify on re-entry
    s_nfc.pn532DrainPending();
    ver = s_nfc.getFirmwareVersion();
    if (!ver) { s_nfc.begin(); ver = s_nfc.getFirmwareVersion(); }
  }
  const uint32_t deadline = millis() + 700;
  int spin = 0;
  while (!ver && (int32_t)(millis() - deadline) < 0) {
    if (featureExitButtonPressed() || isButtonPressed(BTN_LEFT)) {
      s_probeCancelled = true;
      break;
    }
    tft.setTextFont(1); tft.setTextSize(1);
    tft.setTextColor(UI_ICON, FEATURE_BG);
    tft.setCursor(10, 156);
    tft.print("Probing");
    for (int i = 0; i < 3; i++) tft.print(i <= (spin % 3) ? '.' : ' ');
    spin++;
    s_nfc.pn532DrainPending();
    s_nfc.begin(); delay(30);
    ver = s_nfc.getFirmwareVersion();
    if (!ver) delay(60);
  }
  s_nfc.setAckTimeout(1000);
  if (!ver) {
    rfidPn532VerStr(0);
    rfidRestoreBus();
    return false;
  }
  rfidPn532VerStr(ver);
#if defined(BOARD_NM_CYD_C5)
  // Probe ran at 100k; verify 400k actually answers before trusting
  // it for the session, else fall back to 100k (remembered, so
  // rfidAttachBus does not re-force a dead 400k every session).
  s_pn532ClockHz = 400000;
  Wire.setClock(s_pn532ClockHz);
  s_nfc.pn532DrainPending();
  if (!s_nfc.getFirmwareVersion()) {
    s_pn532ClockHz = 100000;
    Wire.setClock(s_pn532ClockHz);
    s_nfc.pn532DrainPending();
    ver = s_nfc.getFirmwareVersion();
    if (!ver) {
      rfidPn532VerStr(0);
      rfidRestoreBus();
      return false;
    }
    rfidPn532VerStr(ver);
  }
#endif
  s_nfc.setPassiveActivationRetries(0x02);
  s_hwOk = true;
  s_attached = true;
  return true;
}

bool probeCancelled() { return s_probeCancelled; }

bool hardwareOk() { return s_hwOk; }

/** Clear retry flag before starting a session (menu loop). */
void clearSessionRetry() { s_rfidRetrySession = false; }

/** @return true once if the user chose Ready on a failure result screen. */
bool consumeSessionRetry() {
  if (!s_rfidRetrySession) {
    return false;
  }
  s_rfidRetrySession = false;
  return true;
}

void resetCloneBuffer() {}

static bool rfidTargetSendResponse(const uint8_t* payload, uint8_t payloadLen) {
  uint8_t tx[64];
  if (payloadLen + 1u > sizeof(tx)) {
    payloadLen = (uint8_t)(sizeof(tx) - 1u);
  }
  tx[0] = 0x8E;
  memcpy(tx + 1, payload, payloadLen);
  return s_nfc.setDataTarget(tx, (uint8_t)(payloadLen + 1u)) != 0;
}

/** Mark 1.30 audit: proper target-mode state machine.
 * TgInitAsTarget ack-only once -> poll RDY (reader activation) ->
 * read response -> TgGetData ack-only -> poll RDY -> read.
 * Old code gated sending on RDY (inverted) so it never targeted. */
static bool rfidTargetGetDataWait(uint8_t* rx, uint8_t* rxLen, unsigned long timeoutMs) {
  if (!s_nfc.getDataTargetStart()) return false;
  const unsigned long t0 = millis();
  while (!s_nfc.pn532Ready()) {
    if (rfidPumpSessionUi() || rfidPollCancel()) { s_nfc.SAMConfig(); return false; }
    if (timeoutMs > 0 && millis() - t0 >= timeoutMs) return false;
    delay(10);
  }
  return s_nfc.getDataTargetRead(rx, rxLen) != 0;
}

static bool rfidTargetWaitReader(const char* tickMsg, unsigned long timeoutMs, uint8_t* rx,
                                 uint8_t* rxLen, bool showWaitLog) {
  for (;;) {
    unsigned long t0 = millis();
    if (showWaitLog) {
      rfidListenShellReset();
      rfidPrint("[*] Waiting for external reader...", UI_DIM_TEXT, false);
    }
    if (!s_nfc.AsTargetStart()) {
      delay(200);
      if (timeoutMs > 0 && millis() - t0 >= timeoutMs) return false;
      continue;
    }
    bool activated = false;
    for (;;) {
      if (rfidPumpSessionUi() || rfidPollCancel()) { s_nfc.SAMConfig(); return false; }
      rfidListenTick(tickMsg, t0);
      if (s_nfc.pn532Ready()) { activated = s_nfc.AsTargetReadResponse() != 0; break; }
      if (timeoutMs > 0 && millis() - t0 >= timeoutMs) break;
      delay(15);
    }
    if (activated) {
      const uint8_t maxLen = *rxLen;
      *rxLen = maxLen;
      if (rfidTargetGetDataWait(rx, rxLen, 3000)) return true;
      continue; // reader vanished; re-target
    }
    s_nfc.SAMConfig(); // abort pending TgInit before panel/retry
    if (timeoutMs == 0) continue;
    char tmsg[128];
    snprintf(tmsg, sizeof(tmsg),
             "No external reader in %lu s.\nTap Ready to wait again.",
             timeoutMs / 1000UL);
    if (!rfidDismissTimeoutPanel("Timeout", tmsg)) return false;
    rfidPrint("[*] Ready - waiting for reader...", UI_DIM_TEXT, false);
  }
}

static bool rfidListenIso14443a(const char* title, const char* footer, uint8_t* uid,
                                uint8_t* uidLenOut, unsigned long timeoutMs, const char* tickMsg,
                                const char* infoBody = nullptr) {
  const char* info = (infoBody && infoBody[0]) ? infoBody : tickMsg;
  for (;;) {
    unsigned long t0 = millis();
    rfidShellListen(title, footer, info);
#if defined(BOARD_NM_CYD_C5)
    // Mark 1.30 ROOT CAUSE of "RFID no scan": startPassiveTargetID-
    // Detection() -> sendCommandCheckAck() waits for the RESPONSE
    // ready bit with a 1000ms timeout. With retries 0xFF the PN532
    // only responds when a card appears, so arming "failed" after
    // 1s, we re-sent InListPassiveTarget every 300ms into a busy
    // chip, and a card presented after entry was almost never
    // reported. Best way (upstream method): bounded passive
    // retries + short blocking readPassiveTargetID() attempts in a
    // loop; Cancel/tick run between attempts (max ~250ms apart).
    // Mark 1.31 async listen: MxRty 0xFF (wait forever in-chip) +
    // ack-only InList + RDY poll 8ms. UI/cancel/tick stay alive the
    // whole wait (was 250ms blocking reads = sticky UI); abort via
    // SAMConfig + drain. Lib start is ack-only since 1.31.
    s_nfc.setPassiveActivationRetries(0xFF);
    bool armed = s_nfc.startPassiveTargetIDDetection(PN532_MIFARE_ISO14443A);
#endif
    for (;;) {
      if (rfidPumpSessionUi()) {
#if defined(BOARD_NM_CYD_C5)
        s_nfc.SAMConfig(); s_nfc.pn532DrainPending();
        s_nfc.setPassiveActivationRetries(0x02);
#endif
        return false;
      }
      rfidListenTick(tickMsg, t0);
      if (rfidPollCancel()) {
#if defined(BOARD_NM_CYD_C5)
        s_nfc.SAMConfig(); s_nfc.pn532DrainPending();
        s_nfc.setPassiveActivationRetries(0x02);
#endif
        return false;
      }
#if defined(BOARD_NM_CYD_C5)
      if (!armed) {
        delay(30);
        armed = s_nfc.startPassiveTargetIDDetection(PN532_MIFARE_ISO14443A);
      } else if (s_nfc.pn532Ready()) {
        if (s_nfc.readDetectedPassiveTargetID(uid, uidLenOut)) {
          s_nfc.setPassiveActivationRetries(0x02);
          return true;
        }
        armed = false; // empty frame; re-arm
      }
#else
      if (s_nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, uidLenOut, 400)) {
        return true;
      }
#endif
      if (millis() - t0 > timeoutMs) {
        char tmsg[96];
        snprintf(tmsg, sizeof(tmsg),
                 "No ISO14443A tag in %lu s.\nTap Ready to listen again.",
                 (unsigned long)(timeoutMs / 1000UL));
#if defined(BOARD_NM_CYD_C5)
        s_nfc.SAMConfig(); s_nfc.pn532DrainPending(); // abort pending InList
        s_nfc.setPassiveActivationRetries(0x02);
#endif
        if (!rfidDismissTimeoutPanel("Timeout", tmsg)) {
          return false;
        }
        rfidPrint("[*] Ready — listening again...", UI_DIM_TEXT, false);
        break;
      }
      delay(12);
    }
  }
}

void sessionErase() {
  static const char kIntro[] =
      "Clears MIFARE Classic data block 4 (16 bytes to 00) using default key A.\n\n"
      "Ultralight / NTAG are not erased by this mode.\n\n"
      "Hold a Classic tag on the coil.";

  rfidAttachBus();
  uint8_t uid[7] = {0};
  uint8_t uidLength = 0;
  if (!rfidListenIso14443a("Erase", "Cancel", uid, &uidLength, (unsigned long)RFID_TAG_LISTEN_TIMEOUT_MS,
                           "Classic tag — block 4 erase", kIntro)) {
    rfidRestoreBus();
    return;
  }

  char uidStr[24] = "";
  uidToHex(uidStr, sizeof(uidStr), uid, uidLength);
  rfidSetDynamicPill("OK", UI_OK);
  rfidSetBandAux(nullptr);
  rfidDynamicBand(0, "Tag detected", uidStr); soundPlay(SoundFx::Card);  // Mark 1.27
  rfidPrint(String("[+] Tag detected ") + uidStr, UI_OK, false);

  CardType ct = detectCardType(uid, uidLength);
  if (ct != MIFARE_CLASSIC) {
    rfidRestoreBus();
    rfidPresentResult("Erase", "Skipped", "This erase only targets MIFARE Classic.");
    return;
  }

  uint8_t keyA[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
  uint8_t emptyBlock[16] = {0};
  if (!s_nfc.mifareclassic_AuthenticateBlock(uid, uidLength, 4, 0, keyA)) {
    rfidRestoreBus();
    rfidResultAndDismiss("Erase", "Auth failed", "Could not authenticate block 4 with key A.");
    return;
  }
  if (!s_nfc.mifareclassic_WriteDataBlock(4, emptyBlock)) {
    rfidRestoreBus();
    rfidResultAndDismiss("Erase", "Write failed", "Block 4 write was rejected.");
    return;
  }

  rfidRestoreBus();
  char body[180];
  snprintf(body, sizeof(body), "UID %s\nBlock 4 cleared (16 bytes zero).", uidStr);
  rfidResultAndDismiss("Erase", "Done", body);
}

void sessionDump() {
  static const char kIntro[] =
      "Reads Classic blocks (Mini/1K/4K) or UL/NTAG user pages.\n\n"
      "Summary here; full hex prints on Serial Monitor.\n\n"
      "Present tag on the coil.";

  rfidAttachBus();
  uint8_t uid[7] = {0};
  uint8_t uidLength = 0;
  if (!rfidListenIso14443a("Dump", "Cancel", uid, &uidLength, (unsigned long)RFID_TAG_LISTEN_TIMEOUT_MS,
                           "Present tag to dump", kIntro)) {
    rfidRestoreBus();
    return;
  }

  char uidStr[24] = "";
  uidToHex(uidStr, sizeof(uidStr), uid, uidLength);
  const uint8_t sak = s_nfc.lastSak(); // size class before probes reselect
  CardType ct = detectCardType(uid, uidLength);
  rfidSetDynamicPill("OK", UI_OK);
  rfidSetBandAux(nullptr);
  rfidDynamicBand(0, "Tag detected", uidStr); soundPlay(SoundFx::Card);  // Mark 1.27
  rfidPrint(String("[+] Tag detected ") + uidStr, UI_OK, false);

  uint8_t keyA[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
  uint8_t data[16];
  int blocksWithData = 0;
  int blocksRead = 0;
  int segmentsExpected = 0;
  bool truncated = false; // size unknown: result must not claim complete

  if (ct == MIFARE_CLASSIC) {
    const int totalBlocks = rfidClassicBlocks(sak); // Mini 20 / 1K 64 / 4K 256
    segmentsExpected = totalBlocks;
    rfidTransitionToProgress("Dump", "Reading Classic blocks", "Cancel",
                             "Reading MIFARE Classic blocks.\nFull hex on Serial Monitor.");
    Serial.println(F("\n--- RFID Dump Classic ---"));
    int authedSector = -1; bool sectorAuthOk = false; // Mark 1.31 auth once/sector
    for (int block = 0; block < totalBlocks; block++) {
      char l2[48];
      snprintf(l2, sizeof(l2), "Block %d / %d", block, totalBlocks - 1);
      rfidDynamicBand(RF_DYN_TOP_PROG, "Dumping MIFARE Classic", l2);
      char infoLine[72];
      snprintf(infoLine, sizeof(infoLine), "Reading block %d of %d.\nFull hex on Serial Monitor.",
               block, totalBlocks - 1);
      rfidRefreshInfoPanel("PROGRESS", infoLine);
      if (rfidPollCancel()) {
        rfidRestoreBus();
        if (!rfidSessionExitRequested()) {
          rfidResultAndDismiss("Dump", "Stopped", "Dump aborted.");
        }
        return;
      }
      const int sector = rfidClassicBlockSector(block);
      if (sector != authedSector) {
        authedSector = sector;
        sectorAuthOk = s_nfc.mifareclassic_AuthenticateBlock(
            uid, uidLength, (uint8_t)rfidClassicSectorFirstBlock(sector), 0, keyA);
        if (!sectorAuthOk) {
          // One tag-lost check per failed sector, then skip the whole
          // sector: no block in it is readable with this key, and
          // re-checking presence per block took ~250ms x every block.
          if (rfidDumpTagLost(uid, uidLength, (unsigned)block)) return;
          const int nextBlock = rfidClassicSectorFirstBlock(sector + 1);
          if (nextBlock > block) block = nextBlock - 1;
          continue;
        }
      }
      const bool ok = s_nfc.mifareclassic_ReadDataBlock((uint8_t)block, data);
      if (ok) {
        blocksRead++;
        bool nz = false;
        for (int i = 0; i < 16; i++) {
          if (data[i] != 0) {
            nz = true;
          }
        }
        if (nz) {
          blocksWithData++;
        }
        Serial.printf("B%d:", block);
        for (int i = 0; i < 16; i++) {
          Serial.printf(" %02X", data[i]);
        }
        Serial.println();
      } else if (rfidDumpTagLost(uid, uidLength, (unsigned)block)) {
        return;
      } else {
        // Tag present but read failed: re-auth for remaining blocks.
        sectorAuthOk = s_nfc.mifareclassic_AuthenticateBlock(
            uid, uidLength, (uint8_t)rfidClassicSectorFirstBlock(sector), 0, keyA);
        if (!sectorAuthOk) authedSector = -1;
      }
    }
  } else if (ct == MIFARE_ULTRALIGHT || ct == NTAG) {
    int maxPages = 16;
    if (ct == NTAG) {
      maxPages = rfidNtagUserEndPage(); // 213/215/216 real user end
      if (maxPages == 0) { maxPages = 36; truncated = true; }
    }
    segmentsExpected = maxPages - 4;
    rfidTransitionToProgress("Dump", "Reading user pages", "Cancel",
                             "Reading Ultralight / NTAG user pages.\nFull hex on Serial Monitor.");
    Serial.println(F("\n--- RFID Dump Ultralight / NTAG ---"));
    for (int page = 4; page < maxPages; page++) {
      char l2[48];
      snprintf(l2, sizeof(l2), "Page %d / %d", page, maxPages - 1);
      rfidDynamicBand(RF_DYN_TOP_PROG, "Dumping pages", l2);
      char infoLine[72];
      snprintf(infoLine, sizeof(infoLine), "Reading page %d of %d.\nFull hex on Serial Monitor.",
               page, maxPages - 1);
      rfidRefreshInfoPanel("PROGRESS", infoLine);
      if (rfidPollCancel()) {
        rfidRestoreBus();
        if (!rfidSessionExitRequested()) {
          rfidResultAndDismiss("Dump", "Stopped", "Dump aborted.");
        }
        return;
      }
      uint8_t pg[4];
      if (s_nfc.mifareultralight_ReadPage((uint8_t)page, pg)) {
        blocksRead++;
        bool nz = false;
        for (int i = 0; i < 4; i++) {
          if (pg[i] != 0) {
            nz = true;
          }
        }
        if (nz) {
          blocksWithData++;
        }
        Serial.printf("P%d:", page);
        for (int i = 0; i < 4; i++) {
          Serial.printf(" %02X", pg[i]);
        }
        Serial.println();
      } else if (rfidDumpTagLost(uid, uidLength, (unsigned)page)) {
        return;
      }
    }
  } else {
    rfidRestoreBus();
    rfidResultAndDismiss("Dump", "Unsupported",
                         "Dump targets Classic or Ultralight/NTAG.\nTag did not match.");
    return;
  }

  const bool tagGoneAtEnd = segmentsExpected > 0 && blocksRead > 0 && blocksRead < segmentsExpected &&
                            !rfidTagStillPresent(uid, uidLength);

  rfidRestoreBus();

  if (blocksRead == 0) {
    rfidResultAndDismiss("Dump", "Read failed", "No blocks/pages could be read.\nCheck tag position and keys.");
    return;
  }

  if (tagGoneAtEnd) {
    char body[160];
    snprintf(body, sizeof(body),
             "UID: %s\nType: %s\n\nOnly %d of %d blocks read before tag left the field.",
             uidStr, cardTypeStr(ct), blocksRead, segmentsExpected);
    rfidResultAndDismiss("Dump", "Tag lost", body);
    return;
  }

  char body[420];
  const bool partial = truncated || (segmentsExpected > 0 && blocksRead < segmentsExpected);
  snprintf(body, sizeof(body),
           "UID: %s\nType: %s\n\n"
           "Segments read OK: %d of %d%s\nBlocks/pages with any non-zero byte: %d\n\n"
           "%s%sOpen Serial Monitor for full hex.",
           uidStr, cardTypeStr(ct), blocksRead, segmentsExpected,
           partial ? " (partial)" : "",
           blocksWithData,
           truncated ? "Tag size unknown: dump may be truncated.\n" : "",
           (partial && !truncated) ? "Some blocks were skipped (auth/key).\n" : "");
  rfidResultAndDismiss("Dump", partial ? "Incomplete" : "Done", body);
}

void sessionDecodeAccess() {
  static const char kIntro[] =
      "Reads MIFARE Classic sector 1 trailer (block 7) and shows raw access bytes.\n"
      "Uses default keys A/B.\n\n"
      "Present a Classic tag on the coil.";

  rfidAttachBus();
  uint8_t uid[7] = {0};
  uint8_t uidLength = 0;
  if (!rfidListenIso14443a("Decode Access", "Cancel", uid, &uidLength,
                           (unsigned long)RFID_TAG_LISTEN_TIMEOUT_MS, "Classic tag", kIntro)) {
    rfidRestoreBus();
    return;
  }

  char uidStr[24] = "";
  uidToHex(uidStr, sizeof(uidStr), uid, uidLength);
  rfidSetDynamicPill("OK", UI_OK);
  rfidSetBandAux(nullptr);
  rfidDynamicBand(0, "Tag detected", uidStr); soundPlay(SoundFx::Card);  // Mark 1.27
  rfidPrint(String("[+] Tag detected ") + uidStr, UI_OK, false);

  CardType ct = detectCardType(uid, uidLength);
  if (ct != MIFARE_CLASSIC) {
    rfidRestoreBus();
    rfidPresentResult("Decode Access", "Skipped", "Only MIFARE Classic sector trailers.");
    return;
  }

  uint8_t keyA[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
  uint8_t keyB[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
  uint8_t blk[16] = {0};
  bool authenticated = false;
  (void)tryMagicBackdoor();
  if (s_nfc.mifareclassic_AuthenticateBlock(uid, uidLength, 7, 0, keyA)) {
    authenticated = true;
  } else if (s_nfc.mifareclassic_AuthenticateBlock(uid, uidLength, 7, 1, keyB)) {
    authenticated = true;
  }

  if (!authenticated || !s_nfc.mifareclassic_ReadDataBlock(7, blk)) {
    rfidRestoreBus();
    rfidResultAndDismiss("Decode Access", "Failed", "Could not read block 7 (sector 1 trailer).");
    return;
  }

  uint8_t a6 = blk[6], a7 = blk[7], a8 = blk[8];
  uint8_t c1 = (uint8_t)((a7 >> 5) & 0x01);
  uint8_t c2 = (uint8_t)((a8 >> 1) & 0x01);
  uint8_t c3 = (uint8_t)((a8 >> 5) & 0x01);
  uint8_t accessCond = (uint8_t)((c1 << 2) | (c2 << 1) | c3);

  rfidRestoreBus();

  char body[420];
  snprintf(body, sizeof(body),
           "UID %s\nSector 1 trailer (block 7):\n"
           "%02X %02X %02X %02X %02X %02X %02X %02X\n"
           "%02X %02X %02X %02X %02X %02X %02X %02X\n\n"
           "Access bytes [6..8]: %02X %02X %02X\n"
           "Condition bits C1..C3 (nibble-style): %u %u %u → code %u\n\n"
           "(Interpret with MFC access-bit tables for your sector.)",
           uidStr, blk[0], blk[1], blk[2], blk[3], blk[4], blk[5], blk[6], blk[7], blk[8], blk[9],
           blk[10], blk[11], blk[12], blk[13], blk[14], blk[15], a6, a7, a8, (unsigned)c1,
           (unsigned)c2, (unsigned)c3, (unsigned)accessCond);
  rfidResultAndDismiss("Decode Access", "Block 7", body);
}

void sessionJamReader() {
  static const char kIntro[] =
      "Puts the PN532 into ISO14443A target mode and sends rapid replies toward "
      "an external reader.\n\nKeep antennas close to the reader coil.\n\n"
      "Stop ends the session.";

  rfidAttachBus();
  rfidShellProgress("Jam Reader", "Preparing target mode...", "Stop", kIntro);

  uint8_t rx[64];
  uint8_t rxLen = sizeof(rx);
  if (!rfidTargetWaitReader("Waiting for reader", RFID_TARGET_WAIT_TIMEOUT_MS, rx, &rxLen, true)) {
    rfidRestoreBus();
    return;
  }

  rfidSetDynamicPill("JAM", UI_WARN);
  rfidSetBandAux(nullptr);
  rfidDynamicBand(0, "Jam active", "Flooding external reader");
  rfidPrint("[+] Reader detected", UI_OK, false); soundPlay(SoundFx::Detect);  // Mark 1.27

  static const uint8_t kJamResp[] = {0xFF, 0xFF, 0xFF, 0xFF};
  unsigned long lastUiMs = 0;
  bool pendingRx = true;

  for (;;) {
    if (rfidPumpSessionUi()) {
      break;
    }
    if (rfidPollCancel()) {
      break;
    }

    if (pendingRx) {
      if (!rfidTargetSendResponse(kJamResp, sizeof(kJamResp))) {
        rfidDynamicBand(0, "Jam active", "Waiting for reader...");
        pendingRx = rfidTargetWaitReader("Waiting for reader", 0, rx, &rxLen, false);
        if (!pendingRx) {
          break;
        }
        rfidPrint("[+] Reader reconnected", UI_OK, false);
        continue;
      }
      pendingRx = false;
    }

    rxLen = sizeof(rx);
    if (rfidTargetGetDataWait(rx, &rxLen, 2000)) { // Mark 1.30 ack-only state machine
      pendingRx = true;
      const unsigned long now = millis();
      if (now - lastUiMs >= 200) {
        rfidDynamicBand(0, "Jam active", "Reader RF collision / flood");
        lastUiMs = now;
      }
    } else {
      const unsigned long now = millis();
      if (now - lastUiMs >= 200) {
        rfidDynamicBand(0, "Jam active", "Waiting for reader...");
        lastUiMs = now;
      }
      pendingRx = rfidTargetWaitReader("Waiting for reader", 0, rx, &rxLen, false);
      if (!pendingRx) {
        break;
      }
      rfidPrint("[+] Reader reconnected", UI_OK, false);
    }
    delay(5);
  }

  s_nfc.SAMConfig();
  s_nfc.setPassiveActivationRetries(0x01); // Mark 1.24
  rfidRestoreBus();
  if (rfidSessionExitRequested()) {
    return;
  }
  rfidResultAndDismiss("Jam Reader", "Stopped", "SAM reconfigured; reader mode restored.");
}

void sessionDisruptEmulate() {
  static const char kIntro[] =
      "Target mode: cycles payloads (FF / 00 / random) on each exchange.\n"
      "Use only on gear you own or are permitted to test.\n\n"
      "Stop ends the session.";

  rfidAttachBus();
  rfidShellProgress("Disrupt Emulate", "Preparing target mode...", "Stop", kIntro);

  uint8_t rx[64];
  uint8_t rxLen = sizeof(rx);
  if (!rfidTargetWaitReader("Waiting for reader", RFID_TARGET_WAIT_TIMEOUT_MS, rx, &rxLen, true)) {
    rfidRestoreBus();
    return;
  }

  rfidSetDynamicPill("TX", UI_WARN);
  rfidSetBandAux(nullptr);
  rfidDynamicBand(0, "Disrupt active", "FF / 00 / random payloads");
  rfidPrint("[+] Reader detected", UI_OK, false); soundPlay(SoundFx::Detect);  // Mark 1.27

  uint8_t txPayload[16];
  uint8_t cycle = 0;
  unsigned long lastUiMs = 0;
  bool pendingRx = true;

  for (;;) {
    if (rfidPumpSessionUi()) {
      break;
    }
    if (rfidPollCancel()) {
      break;
    }

    if (pendingRx) {
      if (cycle % 3 == 0) {
        memset(txPayload, 0xFF, sizeof(txPayload));
      } else if (cycle % 3 == 1) {
        memset(txPayload, 0x00, sizeof(txPayload));
      } else {
        for (unsigned i = 0; i < sizeof(txPayload); i++) {
          txPayload[i] = (uint8_t)(random(256));
        }
      }
      cycle++;

      if (!rfidTargetSendResponse(txPayload, sizeof(txPayload))) {
        rfidDynamicBand(0, "Disrupt active", "Waiting for reader...");
        pendingRx = rfidTargetWaitReader("Waiting for reader", 0, rx, &rxLen, false);
        if (!pendingRx) {
          break;
        }
        rfidPrint("[+] Reader reconnected", UI_OK, false);
        continue;
      }
      pendingRx = false;
    }

    rxLen = sizeof(rx);
    if (rfidTargetGetDataWait(rx, &rxLen, 2000)) { // Mark 1.30 ack-only state machine
      pendingRx = true;
      const unsigned long now = millis();
      if (now - lastUiMs >= 200) {
        rfidDynamicBand(0, "Disrupt active", "FF / 00 / random payloads");
        lastUiMs = now;
      }
    } else {
      const unsigned long now = millis();
      if (now - lastUiMs >= 200) {
        rfidDynamicBand(0, "Disrupt active", "Waiting for reader...");
        lastUiMs = now;
      }
      pendingRx = rfidTargetWaitReader("Waiting for reader", 0, rx, &rxLen, false);
      if (!pendingRx) {
        break;
      }
      rfidPrint("[+] Reader reconnected", UI_OK, false);
    }
    delay(5);
  }

  s_nfc.SAMConfig();
  s_nfc.setPassiveActivationRetries(0x01); // Mark 1.24
  rfidRestoreBus();
  if (rfidSessionExitRequested()) {
    return;
  }
  rfidResultAndDismiss("Disrupt Emulate", "Stopped", "SAM reconfigured.");
}

void sessionCardReader() {
  static const char kIntro[] =
      "Passive ISO14443A read.\n\n"
      "Hold the tag flat on the coil. UID, tag type, and memory samples appear here after scan.";

  uint8_t uid[7] = {0};
  uint8_t uidLength = 0;
  rfidAttachBus();

  if (!rfidListenIso14443a("Card Reader", "Cancel", uid, &uidLength,
                           (unsigned long)RFID_TAG_LISTEN_TIMEOUT_MS,
                           "Listening — present ISO14443A tag", kIntro)) {
    rfidRestoreBus();
    return;
  }

  char uidStr[24] = "";
  uidToHex(uidStr, sizeof(uidStr), uid, uidLength);
  CardType ct = detectCardType(uid, uidLength);

  char classicBlk[200] = "";
  if (ct == MIFARE_CLASSIC) {
    uint8_t keyA[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    uint8_t data[16];
    if (s_nfc.mifareclassic_AuthenticateBlock(uid, uidLength, 0, 0, keyA) &&
        s_nfc.mifareclassic_ReadDataBlock(0, data)) {
      formatClassicBlock0(classicBlk, sizeof(classicBlk), data);
    } else {
      snprintf(classicBlk, sizeof(classicBlk),
               "Sector 0 block 0 was not readable using default key A (FF FF FF FF FF FF).");
    }
  }

  char ulSample[240] = "";
  if (ct == MIFARE_ULTRALIGHT || ct == NTAG) {
    uint8_t pg[4][4];
    bool ok = true;
    for (int pi = 0; pi < 4; pi++) {
      if (!s_nfc.mifareultralight_ReadPage((uint8_t)(4 + pi), pg[pi])) {
        ok = false;
      }
    }
    if (ok) {
      snprintf(ulSample, sizeof(ulSample),
               "User memory sample (pages 4–7, 4 bytes each):\n"
               "P4  %02X %02X %02X %02X\n"
               "P5  %02X %02X %02X %02X\n"
               "P6  %02X %02X %02X %02X\n"
               "P7  %02X %02X %02X %02X",
               pg[0][0], pg[0][1], pg[0][2], pg[0][3], pg[1][0], pg[1][1], pg[1][2], pg[1][3],
               pg[2][0], pg[2][1], pg[2][2], pg[2][3], pg[3][0], pg[3][1], pg[3][2], pg[3][3]);
    } else {
      snprintf(ulSample, sizeof(ulSample), "Pages 4–7 could not all be read.");
    }
  }

  const char* fw = s_pn532VerStr[0] ? s_pn532VerStr : "PN532 (version not cached)";
  char body[640];
  snprintf(body, sizeof(body),
           "Reader IC: %s\n\n"
           "UID (hex): %s\n"
           "UID length: %u bytes\n"
           "Detected type: %s\n"
           "Type code (internal): %d\n",
           fw, uidStr, (unsigned)uidLength, cardTypeStr(ct), (int)ct);

  if (ct == MIFARE_CLASSIC && classicBlk[0]) {
    size_t len = strlen(body);
    snprintf(body + len, sizeof(body) - len, "\n%s", classicBlk);
  }
  if ((ct == MIFARE_ULTRALIGHT || ct == NTAG) && ulSample[0]) {
    size_t len = strlen(body);
    snprintf(body + len, sizeof(body) - len, "\n\n%s", ulSample);
  }
  if (ct == MIFARE_DESFIRE) {
    size_t len = strlen(body);
    snprintf(body + len, sizeof(body) - len, "\n\n"
             "DESFire / ISO-DEP-style tag detected.\n"
             "This tool only dumps UID here; full DESFire ops need other APDUs.");
  }
  if (ct == UNKNOWN) {
    size_t len = strlen(body);
    snprintf(body + len, sizeof(body) - len, "\n\n"
             "Family could not be determined from quick probes.");
  }

  rfidRestoreBus();

  /* Mark 1.33: show the built details (UID/type/block0/pages).
   * Before, body was discarded and only the UID line appeared. */
  soundPlay(SoundFx::Card);
  rfidResultAndDismiss("Card Reader", cardTypeStr(ct), body);
}

static uint8_t s_srcData[16][3][16];
static uint8_t s_srcPages[MORTALDIV_RFID_SRC_PAGES][4];


// Mark 1.33 Clone helpers: failed auth deselects card -> re-select
// before next key; common-key dictionary with a working-key cache
// across sectors; cancel polled between keys; partial clone (one
// failed sector no longer aborts the whole clone).
static bool rfidReselect(const uint8_t* uid, uint8_t uidLen) {
  uint8_t u2[7] = {0}; uint8_t l2 = 0;
  // Mark 1.33: 150 ms reselect (was 400 ms x up to 16 auths/sector)
  if (!s_nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, u2, &l2, 150)) return false;
  return l2 == uidLen && memcmp(u2, uid, uidLen) == 0;
}
static const uint8_t kCloneKeys[][6] = {
  {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF},{0x00,0x00,0x00,0x00,0x00,0x00},
  {0xA0,0xA1,0xA2,0xA3,0xA4,0xA5},{0xD3,0xF7,0xD3,0xF7,0xD3,0xF7},
  {0xB0,0xB1,0xB2,0xB3,0xB4,0xB5},{0xAA,0xBB,0xCC,0xDD,0xEE,0xFF},
  {0x4D,0x3A,0x99,0xC3,0x51,0xDD},{0x1A,0x98,0x2C,0x7E,0x45,0x9A}};
struct CloneKeyCache {
  bool valid = false;
  int8_t keyIdx = -1; // index into kCloneKeys, -1 = none
  uint8_t keyType = 0; // 0=A, 1=B
};
static bool s_cloneCancelled = false;
static bool s_cloneTagLost = false; // reselect failed: tag left the coil
static bool cloneTryKey(uint8_t* uid, uint8_t uidLen, uint8_t sector,
                        int8_t keyIdx, uint8_t keyType, CloneKeyCache* cache) {
  uint8_t key[6]; memcpy(key, kCloneKeys[keyIdx], 6);
  if (s_nfc.mifareclassic_AuthenticateBlock(uid, uidLen, sector * 4, keyType, key)) {
    if (cache) {
      cache->valid = true;
      cache->keyIdx = keyIdx;
      cache->keyType = keyType;
    }
    return true;
  }
  return false;
}
static bool cloneAuthSector(uint8_t* uid, uint8_t uidLen, uint8_t sector,
                            CloneKeyCache* cache = nullptr) {
  // Cached working key first: most cards use one key everywhere,
  // so sectors 1..15 normally authenticate on the first try.
  if (cache && cache->valid && cache->keyIdx >= 0) {
    if (cloneTryKey(uid, uidLen, sector, cache->keyIdx, cache->keyType, cache)) return true;
    if (!rfidReselect(uid, uidLen)) { s_cloneTagLost = true; return false; }
  }
  for (int8_t ki = 0; ki < (int8_t)(sizeof(kCloneKeys) / sizeof(kCloneKeys[0])); ki++) {
    for (uint8_t keyType = 0; keyType < 2; keyType++) {
      if (cache && cache->valid && cache->keyIdx == ki && cache->keyType == keyType) {
        continue; // already tried above
      }
      if (rfidPollCancel()) { s_cloneCancelled = true; return false; }
      if (cloneTryKey(uid, uidLen, sector, ki, keyType, cache)) return true;
      if (!rfidReselect(uid, uidLen)) { s_cloneTagLost = true; return false; }
    }
  }
  return false;
}
void sessionClone() {
  uint8_t uid[7] = {0};
  uint8_t uidLength = 0;
  uint8_t data[16];
  uint8_t srcUidCopy[7] = {0};
  uint8_t srcUidLen = 0;
  s_cloneCancelled = false;
  s_cloneTagLost = false;

#if RFID_UID_CLONE
  const char* introFoot =
      "Common keys tried (cached per card). Partial clone if some sectors use issuer keys.\n"
      "UID clone needs a magic (Gen1/Gen2) blank; a genuine blank keeps its UID.";
#else
  const char* introFoot = "Common keys tried. UID block may stay factory.";
#endif

  char introBody[280];
  snprintf(introBody, sizeof(introBody),
           "Two-tag flow: read source, confirm, then write a blank of the same type.\n\n%s\n\n"
           "Step 1/4: present the SOURCE tag on the coil.",
           introFoot);

  rfidAttachBus();
  if (!rfidListenIso14443a("Clone", "Cancel", uid, &uidLength,
                           (unsigned long)RFID_CLONE_PHASE_TIMEOUT_MS,
                           "Step 1/4 — Present SOURCE tag", introBody)) {
    rfidRestoreBus();
    return;
  }

  memcpy(srcUidCopy, uid, uidLength);
  srcUidLen = uidLength;
  char uidStr[24] = "";
  uidToHex(uidStr, sizeof(uidStr), uid, uidLength);
  rfidSetDynamicPill("OK", UI_OK);
  rfidSetBandAux(nullptr);
  rfidDynamicBand(0, "Source tag detected", uidStr); soundPlay(SoundFx::Card);
  rfidPrint(String("[+] Source ") + uidStr, UI_OK, false);

  const uint8_t srcSak = s_nfc.lastSak();
  CardType srcType = detectCardType(uid, uidLength);
  if (srcType == UNKNOWN || srcType == MIFARE_DESFIRE) {
    rfidRestoreBus();
    char msg[200];
    snprintf(msg, sizeof(msg), "%s\nSAK 0x%02X ATQA 0x%04X UID %s\nClone needs Classic/Ultralight/NTAG. DESFire/bank/phone cannot clone.",
             srcType == MIFARE_DESFIRE ? "DESFire/ISO14443-4 card." : "Could not classify tag.",
             s_nfc.lastSak(), s_nfc.lastAtqa(), uidStr);
    rfidResultAndDismiss("Clone", "Unsupported", msg);
    return;
  }

  memset(s_srcData, 0, sizeof(s_srcData));
  memset(s_srcPages, 0, sizeof(s_srcPages));
  bool srcBlockOk[16][3] = {}; // per-block partial, not per-sector
  bool srcPageOk[MORTALDIV_RFID_SRC_PAGES] = {false};
  int sectorsRead = 0, sectorsFailed = 0, firstFailSector = -1;
  int srcBlocksRead = 0;
  int pagesRead = 0, pagesFailed = 0;
  // Honest size limits: clone buffer holds the first 16 Classic
  // sectors (4K sectors 16-39 are NOT cloned) and
  // MORTALDIV_RFID_SRC_PAGES NTAG pages. Anything beyond is
  // reported truncated/partial, never as a finished clone.
  const int srcSectorsTotal = (srcType == MIFARE_CLASSIC) ? rfidClassicSectors(srcSak) : 0;
  const int cloneSectors = (srcSectorsTotal < 16) ? srcSectorsTotal : 16;
  bool truncated = (srcSectorsTotal > 16);
  int srcEndPage = 16;   // exclusive user-page end (source)
  int cloneEndPage = 16; // capped by the page buffer
  CloneKeyCache srcKeys;

  if (srcType == MIFARE_CLASSIC) {
    rfidTransitionToProgress("Clone", "Step 2/4 — Read source", "Cancel",
                             "Reading source Classic data blocks.");
    for (uint8_t sector = 0; sector < (uint8_t)cloneSectors; sector++) {
      char l2[48];
      snprintf(l2, sizeof(l2), "Sector %u / %d", (unsigned)sector, cloneSectors - 1);
      rfidDynamicBand(RF_DYN_TOP_PROG, "Classic — reading data blocks", l2);
      char infoLine[64];
      snprintf(infoLine, sizeof(infoLine), "Reading sector %u of %d.", (unsigned)sector,
               cloneSectors - 1);
      rfidRefreshInfoPanel("PROGRESS", infoLine);
      if (rfidPollCancel()) {
        rfidRestoreBus();
        return;
      }
      const bool auth = cloneAuthSector(uid, uidLength, sector, &srcKeys);
      if (s_cloneCancelled) {
        rfidRestoreBus();
        return;
      }
      if (s_cloneTagLost) { // abort: do not grind remaining sectors
        rfidRestoreBus();
        rfidResultAndDismiss("Clone", "Tag lost",
                             "Source tag left the field during read. Nothing was written.");
        return;
      }
      int blocksOk = 0;
      if (auth) {
        for (uint8_t block = 0; block < 3; block++) {
          const uint8_t blockNum = (uint8_t)(sector * 4 + block);
          if (s_nfc.mifareclassic_ReadDataBlock(blockNum, data)) {
            memcpy(s_srcData[sector][block], data, 16);
            srcBlockOk[sector][block] = true;
            blocksOk++;
            srcBlocksRead++;
          }
        }
      }
      // Per-block partial: readable blocks clone even if a sibling
      // block in the same sector failed.
      if (blocksOk == 3) {
        sectorsRead++;
      } else {
        sectorsFailed++;
        if (firstFailSector < 0) firstFailSector = sector;
        rfidPrint(String("[!] Sector ") + sector + " partly unreadable", UI_WARN, false);
        if (!rfidReselect(uid, uidLength)) {
          rfidRestoreBus();
          rfidResultAndDismiss("Clone", "Tag lost",
                               "Source tag left the field during read. Nothing was written.");
          return;
        }
      }
    }
  } else { // Ultralight / NTAG
    srcEndPage = 16;
    if (srcType == NTAG) {
      srcEndPage = rfidNtagUserEndPage(); // 213/215/216 real user end
      if (srcEndPage == 0) { srcEndPage = 36; truncated = true; }
    }
    cloneEndPage = srcEndPage;
    if (cloneEndPage > MORTALDIV_RFID_SRC_PAGES) {
      cloneEndPage = MORTALDIV_RFID_SRC_PAGES;
      truncated = true;
    }
    rfidTransitionToProgress("Clone", "Step 2/4 — Read source", "Cancel",
                             "Reading source Ultralight / NTAG user pages.");
    for (int page = 4; page < cloneEndPage; page++) {
      char l2[40];
      snprintf(l2, sizeof(l2), "Page %d / %d", page, cloneEndPage - 1);
      rfidDynamicBand(RF_DYN_TOP_PROG, "Ultralight / NTAG — user pages", l2);
      char infoLine[64];
      snprintf(infoLine, sizeof(infoLine), "Reading page %d of %d.", page, cloneEndPage - 1);
      rfidRefreshInfoPanel("PROGRESS", infoLine);
      if (rfidPollCancel()) {
        rfidRestoreBus();
        return;
      }
      if (s_nfc.mifareultralight_ReadPage((uint8_t)page, data)) {
        memcpy(s_srcPages[page], data, 4);
        srcPageOk[page] = true;
        pagesRead++;
      } else {
        pagesFailed++;
        if (!rfidTagStillPresent(uid, uidLength)) { // abort, not minutes of timeouts
          rfidRestoreBus();
          rfidResultAndDismiss("Clone", "Tag lost",
                               "Source tag left the field during read. Nothing was written.");
          return;
        }
      }
      delay(5);
    }
  }

  rfidRestoreBus();

  const bool nothingRead = (srcType == MIFARE_CLASSIC) ? (srcBlocksRead == 0)
                                                       : (pagesRead == 0);
  if (nothingRead) {
    char msg[260];
    if (srcType == MIFARE_CLASSIC && firstFailSector >= 0) {
      snprintf(msg, sizeof(msg),
               "No sector could be read (first failed: sector %d).\n"
               "Source UID %s type %s.\nKeys are not default/common; issuer-key cards cannot clone without their keys.",
               firstFailSector, uidStr, cardTypeStr(srcType));
    } else {
      snprintf(msg, sizeof(msg),
               "No data could be read from the source.\nSource UID %s type %s.",
               uidStr, cardTypeStr(srcType));
    }
    rfidResultAndDismiss("Clone", "Read failed", msg);
    return;
  }

  const bool partialRead = truncated || (sectorsFailed > 0 || pagesFailed > 0);
  char confirmInfo[320];
  if (srcType == MIFARE_CLASSIC) {
    snprintf(confirmInfo, sizeof(confirmInfo),
             "%sSource: %d/%d sectors fully read (%d blocks)%s.\n\n"
             "Remove the source tag, then tap Clone to present a blank of the same type.\n"
             "Sector trailers/keys are not copied. Back cancels without writing.",
             partialRead ? "PARTIAL clone. " : "", sectorsRead, cloneSectors, srcBlocksRead,
             truncated ? " (4K: sectors past 15 are NOT cloned)"
                       : (partialRead ? " (unreadable blocks skipped, not zero-filled)" : ""));
  } else {
    snprintf(confirmInfo, sizeof(confirmInfo),
             "%sSource: %d pages read%s. UID pages are not cloned on Ultralight/NTAG.\n\n"
             "Remove the source tag, then tap Clone to present a blank of the same type.\n"
             "Back cancels without writing.",
             partialRead ? "PARTIAL clone. " : "", pagesRead,
             truncated ? " (tag larger than clone buffer: truncated)"
                       : (partialRead ? " (failed pages skipped)" : ""));
  }
  char confirmDetail[72];
  snprintf(confirmDetail, sizeof(confirmDetail), "%s  %s%s", uidStr, cardTypeStr(srcType),
           partialRead ? "  PARTIAL" : "");
  char confirmLog[160];
  snprintf(confirmLog, sizeof(confirmLog),
           "[+] Source copied (%s, %s)%s.\n[*] Remove source — tap Clone.",
           uidStr, cardTypeStr(srcType), partialRead ? " PARTIAL" : "");

  if (!rfidRunTwoBoxConfirm("Clone", "Step 3/4 — Confirm clone", confirmDetail, confirmLog,
                            confirmInfo, "Clone")) {
    return;
  }

  static const char kBlankInfo[] =
      "Step 4/4: present a blank tag of the same type as the source.\n\n"
      "Writing starts automatically after the blank tag is detected.";

  rfidAttachBus();
  if (!rfidListenIso14443a("Clone", "Cancel", uid, &uidLength,
                           (unsigned long)RFID_CLONE_PHASE_TIMEOUT_MS,
                           "Step 4/4 — Present BLANK tag", kBlankInfo)) {
    rfidRestoreBus();
    return;
  }

  char blankUidStr[24] = "";
  uidToHex(blankUidStr, sizeof(blankUidStr), uid, uidLength);
  rfidSetDynamicPill("OK", UI_OK);
  rfidSetBandAux(nullptr);
  rfidDynamicBand(0, "Blank tag detected", blankUidStr);
  soundPlay(SoundFx::Card);
  rfidPrint(String("[+] Blank ") + blankUidStr, UI_OK, false);

  // Blank must not be the source tag itself.
  if (uidLength == srcUidLen && memcmp(uid, srcUidCopy, uidLength) == 0) {
    rfidRestoreBus();
    rfidResultAndDismiss("Clone", "Same tag",
                         "That is the SOURCE tag (same UID).\nRemove it and present a blank tag instead. Nothing was written.");
    return;
  }

  const uint8_t blankSak = s_nfc.lastSak();
  CardType blankType = detectCardType(uid, uidLength);
  if (blankType != srcType) {
    rfidRestoreBus();
    char msg[160];
    snprintf(msg, sizeof(msg), "Source is %s, blank is %s.\nBlank must match the source family. Nothing was written.",
             cardTypeStr(srcType), cardTypeStr(blankType));
    rfidResultAndDismiss("Clone", "Type mismatch", msg);
    return;
  }

  bool cloneOk = !partialRead && !truncated;
  int blocksDone = 0, blocksVerified = 0, verifyFailed = 0;
  int sectorsWritten = 0, sectorsWriteFailed = 0;
#if RFID_UID_CLONE
  bool uidWritten = false;
  const char* uidMethod = "not attempted";
#endif
  CloneKeyCache blankKeys;
  s_cloneCancelled = false;
  s_cloneTagLost = false;
  // Cancel tapped while the blank was being detected must stop the
  // clone before anything (especially the UID block) is written.
  if (rfidPollCancel()) {
    rfidRestoreBus();
    if (!rfidSessionExitRequested()) {
      rfidResultAndDismiss("Clone", "Stopped", "Clone cancelled. Nothing was written.");
    }
    return;
  }
  if (blankType == MIFARE_CLASSIC && rfidClassicSectors(blankSak) < cloneSectors) {
    truncated = true; // blank smaller than source (e.g. Mini/1K blank, 4K source)
  }

  if (blankType == MIFARE_CLASSIC) {
#if RFID_UID_CLONE
    /* UID first. Gen2/CUID: direct block0 write after auth.
     * Gen1: magic backdoor, tried only if the Gen2 write failed
     * (probing every blank with the backdoor deselects genuine
     * cards). After a UID write the card answers to the NEW UID:
     * re-select and re-authenticate with it before anything else. */
    bool wrote = false;
    if (uidLength == 4 && srcUidLen == 4 && srcBlockOk[0][0]) {
      uint8_t block0Data[16];
      memcpy(block0Data, srcUidCopy, 4);
      block0Data[4] = (uint8_t)(block0Data[0] ^ block0Data[1] ^ block0Data[2] ^ block0Data[3]);
      memcpy(&block0Data[5], &s_srcData[0][0][5], 11);

      // Latch every cancel poll: the tap edge is consumed by the
      // first poll, so an unlatched check would let the next
      // branch write anyway.
      auto cancelLatched = []() {
        if (rfidPollCancel() || rfidSessionExitRequested()) s_cloneCancelled = true;
        return s_cloneCancelled;
      };
      if (cloneAuthSector(uid, uidLength, 0, &blankKeys) && !cancelLatched()) {
        wrote = s_nfc.mifareclassic_WriteDataBlock(0, block0Data);
        if (wrote) uidMethod = "Gen2/CUID direct write";
      }
      if (!wrote && !cancelLatched()) {
        (void)rfidReselect(uid, uidLength);
        if (tryMagicBackdoor() && !cancelLatched()) {
          wrote = s_nfc.mifareclassic_WriteDataBlock(0, block0Data);
          if (wrote) uidMethod = "Gen1 magic backdoor";
        }
      }
      if (wrote) {
        // Card now has the source UID: switch identity, verify.
        memcpy(uid, srcUidCopy, 4);
        uidLength = 4;
        if (rfidReselect(uid, uidLength) &&
            cloneAuthSector(uid, uidLength, 0, &blankKeys) &&
            s_nfc.mifareclassic_ReadDataBlock(0, data) &&
            memcmp(data, block0Data, 16) == 0) {
          uidWritten = true;
          blocksDone++;
          blocksVerified++;
        } else {
          uidMethod = "write acked but read-back with new UID failed";
          verifyFailed++;
        }
      } else {
        uidMethod = "FAILED - blank not magic, UID unchanged";
        (void)rfidReselect(uid, uidLength); // genuine card: back to old UID
      }
    } else {
      uidMethod = "skipped (7-byte UID or sector 0 unreadable)";
    }
    if (!uidWritten) cloneOk = false;
    // Cancel during the UID phase is latched: never fall through
    // into the sector writes (the tap edge was already consumed).
    if (s_cloneCancelled || rfidSessionExitRequested()) {
      rfidRestoreBus();
      if (!rfidSessionExitRequested()) {
        rfidResultAndDismiss("Clone", "Stopped",
                             wrote ? "Clone cancelled after UID write. Blank may have the new UID only."
                                   : "Clone cancelled. Nothing was written.");
      }
      return;
    }
#endif
    rfidTransitionToProgress("Clone", "Writing — Classic", "Cancel",
                             "Writing copied Classic blocks to blank tag.");
    for (uint8_t sector = 0; sector < (uint8_t)cloneSectors; sector++) {
      if (!srcBlockOk[sector][0] && !srcBlockOk[sector][1] && !srcBlockOk[sector][2]) {
        continue; // partial: never zero-fill
      }
      char l2[40];
      snprintf(l2, sizeof(l2), "Sector %u / %d", (unsigned)sector, cloneSectors - 1);
      rfidDynamicBand(RF_DYN_TOP_PROG, "Writing copied blocks", l2);
      char infoLine[64];
      snprintf(infoLine, sizeof(infoLine), "Writing sector %u of %d.", (unsigned)sector,
               cloneSectors - 1);
      rfidRefreshInfoPanel("PROGRESS", infoLine);
      if (rfidPollCancel()) {
        rfidRestoreBus();
        if (!rfidSessionExitRequested()) {
          rfidResultAndDismiss("Clone", "Stopped", "Clone aborted mid-write. Blank may be partly written.");
        }
        return;
      }
      const bool auth = cloneAuthSector(uid, uidLength, sector, &blankKeys);
      if (s_cloneCancelled || s_cloneTagLost) {
        rfidRestoreBus();
        if (!rfidSessionExitRequested()) {
          rfidResultAndDismiss("Clone", s_cloneTagLost ? "Tag lost" : "Stopped",
                               "Clone aborted mid-write. Blank may be partly written.");
        }
        return;
      }
      bool sectorOk = auth;
      for (uint8_t block = 0; block < 3; block++) {
        if (!srcBlockOk[sector][block]) { sectorOk = false; continue; }
        if (rfidPollCancel()) {
          rfidRestoreBus();
          if (!rfidSessionExitRequested()) {
            rfidResultAndDismiss("Clone", "Stopped",
                                 "Clone aborted mid-write. Blank may be partly written.");
          }
          return;
        }
        const uint8_t blockNum = (uint8_t)(sector * 4 + block);
#if RFID_UID_CLONE
        if (sector == 0 && block == 0) continue; // handled above
#endif
        if (!auth) { sectorOk = false; continue; }
        if (!s_nfc.mifareclassic_WriteDataBlock(blockNum, s_srcData[sector][block])) {
          sectorOk = false;
          cloneOk = false;
          continue;
        }
        blocksDone++;
        // Read-back verify while still authenticated to this sector.
        if (s_nfc.mifareclassic_ReadDataBlock(blockNum, data) &&
            memcmp(data, s_srcData[sector][block], 16) == 0) {
          blocksVerified++;
        } else {
          verifyFailed++;
          sectorOk = false;
          cloneOk = false;
        }
      }
      if (sectorOk) sectorsWritten++; else { sectorsWriteFailed++; cloneOk = false; }
      if (!auth) (void)rfidReselect(uid, uidLength);
    }
  } else { // Ultralight / NTAG
    int blankEndPage = 16;
    if (blankType == NTAG) {
      blankEndPage = rfidNtagUserEndPage();
      if (blankEndPage == 0) { blankEndPage = cloneEndPage; truncated = true; }
    }
    int maxPages = cloneEndPage;
    if (blankEndPage < maxPages) { maxPages = blankEndPage; truncated = true; cloneOk = false; }
    rfidTransitionToProgress("Clone", "Writing — Ultralight / NTAG", "Cancel",
                             "Writing copied pages to blank tag.");
    for (int page = 4; page < maxPages; page++) {
      if (!srcPageOk[page]) continue;
      char l2[40];
      snprintf(l2, sizeof(l2), "Page %d / %d", page, maxPages - 1);
      rfidDynamicBand(RF_DYN_TOP_PROG, "Writing copied pages", l2);
      char infoLine[64];
      snprintf(infoLine, sizeof(infoLine), "Writing page %d of %d.", page, maxPages - 1);
      rfidRefreshInfoPanel("PROGRESS", infoLine);
      if (rfidPollCancel()) {
        rfidRestoreBus();
        if (!rfidSessionExitRequested()) {
          rfidResultAndDismiss("Clone", "Stopped", "Clone aborted mid-write. Blank may be partly written.");
        }
        return;
      }
      if (!s_nfc.mifareultralight_WritePage((uint8_t)page, s_srcPages[page])) {
        cloneOk = false;
        if (!rfidTagStillPresent(uid, uidLength)) {
          rfidRestoreBus();
          rfidResultAndDismiss("Clone", "Tag lost",
                               "Blank tag left the field mid-write. Blank may be partly written.");
          return;
        }
        continue;
      }
      blocksDone++;
      uint8_t pg[4];
      if (s_nfc.mifareultralight_ReadPage((uint8_t)page, pg) &&
          memcmp(pg, s_srcPages[page], 4) == 0) {
        blocksVerified++;
      } else {
        verifyFailed++;
        cloneOk = false;
      }
    }
  }

  rfidRestoreBus();

  char summary[640];
  const char* fw = s_pn532VerStr[0] ? s_pn532VerStr : "PN532";
  if (srcType == MIFARE_CLASSIC) {
    snprintf(summary, sizeof(summary),
             "%s\n\n"
             "Source UID: %s\n"
             "Blank UID:    %s\n"
             "Tag type:     %s (%d sectors, %d cloned)\n"
             "Reader IC:    %s\n\n"
             "Sectors fully read: %d/%d, written OK: %d, write failed: %d\n"
             "Blocks written: %d, read-back verified: %d, verify failed: %d\n"
#if RFID_UID_CLONE
             "Magic UID write: %s\n"
#endif
             "Trailers/keys/access bits not copied (blank keeps its own).%s",
             cloneOk ? "Clone finished." : "PARTIAL clone (see counts).",
             uidStr, blankUidStr, cardTypeStr(srcType), srcSectorsTotal, cloneSectors, fw,
             sectorsRead, cloneSectors, sectorsWritten, sectorsWriteFailed,
             blocksDone, blocksVerified, verifyFailed,
#if RFID_UID_CLONE
             uidMethod,
#endif
             truncated ? "\nTRUNCATED: tag larger than clone buffer/blank."
                       : (partialRead ? "\nUnreadable source blocks were skipped, not zero-filled." : ""));
  } else {
    snprintf(summary, sizeof(summary),
             "%s\n\n"
             "Source UID: %s\n"
             "Blank UID:    %s (UID not cloned on Ultralight/NTAG)\n"
             "Tag type:     %s\n"
             "Reader IC:    %s\n\n"
             "Pages read: %d, written: %d, read-back verified: %d, verify failed: %d%s",
             cloneOk ? "Clone finished." : "PARTIAL clone (see counts).",
             uidStr, blankUidStr, cardTypeStr(srcType), fw,
             pagesRead, blocksDone, blocksVerified, verifyFailed,
             truncated ? "\nTRUNCATED: tag larger than clone buffer/blank." : "");
  }

  rfidResultAndDismiss("Clone", cloneOk ? "Done" : "Partial / failed", summary);
}

void sessionTagDisrupt() {
  static const char kIntro[] =
      "Writes sector trailer blocks on MIFARE Classic (default key A).\n"
      "Bad access bits can brick a tag.\n\n"
      "Only use tags you own or are allowed to modify.\n\n"
      "Present a Classic tag (~12 s window).";

  uint8_t uid[7] = {0};
  uint8_t uidLength = 0;
  uint8_t maliciousData[16];
  uint8_t key[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
  static const uint8_t sectorTrailers[] = {3,  7,  11, 15, 19, 23, 27, 31,
                                           35, 39, 43, 47, 51, 55, 59, 63};
  bool any = false;
  int trailersOk = 0;
  int authFail = 0;

  rfidAttachBus();
  if (!rfidListenIso14443a("Tag Disrupt", "Cancel", uid, &uidLength, 12000UL,
                           "Classic tag — hold on coil (~12 s window)", kIntro)) {
    rfidRestoreBus();
    return;
  }

  CardType ct = detectCardType(uid, uidLength);
  char uidStr[24] = "";
  uidToHex(uidStr, sizeof(uidStr), uid, uidLength);
  rfidSetDynamicPill("OK", UI_OK);
  rfidSetBandAux(nullptr);
  rfidDynamicBand(0, "Tag detected", uidStr); soundPlay(SoundFx::Card);  // Mark 1.27
  rfidPrint(String("[+] Tag detected ") + uidStr, UI_OK, false);

  if (ct != MIFARE_CLASSIC) {
    rfidRestoreBus();
    char msg[120];
    snprintf(msg, sizeof(msg), "Tag types as %s.\nDisrupt targets Classic trailers only.",
             cardTypeStr(ct));
    rfidResultAndDismiss("Tag Disrupt", "Skipped", msg);
    return;
  }

  rfidTransitionToProgress("Tag Disrupt", "Writing sector trailers", "Cancel",
                           "Rotating trailer write patterns.\n16 sector trailers targeted.");
  rfidSetDynamicPill("WRITE", UI_WARN);
  for (uint8_t i = 0; i < 16; i++) {
    uint8_t block = sectorTrailers[i];
    char l2[48];
    snprintf(l2, sizeof(l2), "Trailer block %u — sector %u", (unsigned)block, (unsigned)i);
    rfidDynamicBand(RF_DYN_TOP_PROG, "Rotating trailer pattern", l2);
    char infoLine[72];
    snprintf(infoLine, sizeof(infoLine), "Writing trailer block %u (sector %u).", (unsigned)block,
             (unsigned)i);
    rfidRefreshInfoPanel("PROGRESS", infoLine);
    if (rfidPollCancel()) {
      rfidRestoreBus();
      if (!rfidSessionExitRequested()) {
        rfidResultAndDismiss("Tag Disrupt", "Stopped", "Aborted mid-write.");
      }
      return;
    }

    if (i % 3 == 0) {
      memset(maliciousData, 0xFF, 16);
    } else if (i % 3 == 1) {
      memset(maliciousData, 0x00, 16);
    } else {
      for (uint8_t j = 0; j < 16; j++) {
        maliciousData[j] = (uint8_t)random(256);
      }
    }
    maliciousData[6] = 0x00;
    maliciousData[7] = 0x00;
    maliciousData[8] = 0x00;

    if (!s_nfc.mifareclassic_AuthenticateBlock(uid, uidLength, block, 0, key)) {
      authFail++;
    } else if (s_nfc.mifareclassic_WriteDataBlock(block, maliciousData)) {
      any = true;
      trailersOk++;
    }
    delay(35);
  }

  rfidRestoreBus();

  char msg[320];
  const char* fw = s_pn532VerStr[0] ? s_pn532VerStr : "PN532";
  snprintf(msg, sizeof(msg),
           "Tag UID: %s\n"
           "Reader IC: %s\n\n"
           "Sector trailers touched: %d / 16\n"
           "Key A auth failures:    %d\n\n"
           "%s\n\n"
           "Patterns alternate FF / 00 / random on trailers.\n"
           "Access bits may brick the tag.",
           uidStr, fw, trailersOk, authFail,
           any ? "At least one trailer write succeeded." : "No trailer writes succeeded.");

  rfidResultAndDismiss("Tag Disrupt", any ? "Finished" : "No writes", msg);
}

} // namespace RfidNfc
