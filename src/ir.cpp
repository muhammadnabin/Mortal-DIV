#include <Arduino.h>
#include <IRrecv.h>
#include <IRremoteESP8266.h>
#include <IRsend.h>
#include <IRutils.h>
#include <ArduinoJson.h>
#include <SD.h>
#include <algorithm>
#include <cstring>
#include <vector>
#include "KeyboardUI.h"
#include "Touchscreen.h"
#include "icon.h"
#include "shared.h"
#include "utils.h"
#include "sound.h" // Mark 1.29
// Green Matrix background everywhere (no black text boxes).
#ifdef TFT_BLACK
#undef TFT_BLACK
#endif
#define TFT_BLACK FEATURE_BG
// Mark 1.34 Mortal TV-B-Gone: included in exactly ONE translation
// unit (this file) -- its tables are static const, so a second
// include would duplicate ~227KB of flash. Feature code is the
// IRMortalTvBgone namespace at the end of this file.
#include "../tvbgone/mortal_tv_b_gone.h"

static constexpr int kIrScreenH = 320;

static int irContentBottom() {
  return featureHasTouchNavBar() ? touchNavContentBottomY() : kIrScreenH;
}

static void irClearBody(uint16_t color = FEATURE_BG) {
  if (featureHasTouchNavBar()) {
    featureClearContent(color);
  } else {
    tft.fillScreen(color);
  }
}

static void irClearContentFrom(int topY, uint16_t color = FEATURE_BG) {
  const int bottom = irContentBottom();
  if (bottom > topY) {
    tft.fillRect(0, topY, 240, bottom - topY, color);
  }
}

static void irRedrawNavChrome() {
  redrawTouchButtonBar();
  maintainTouchNavBar();
}

static void irSetCaptureNavLabels() {
  setTouchNavLabels("Rep-", "Save", "Exit", "Send", "Rep+");
}

static void irSetSavedNavLabels() {
  setTouchNavLabels("Delete", "Next", "Exit", "Prev", "TX");
}

static void irSetUniversalRemoteNavLabels() {
  setTouchNavLabels("Prev", "Browse", "Exit", "Reload", "Next");
}

static void irSetUniversalBrowseNavLabels() {
  setTouchNavLabels("Back", "Next", "Exit", "Prev", "Select");
}


namespace IRRemoteFeature {

static constexpr uint16_t kRecvPin = IR_RX_PIN;
static constexpr uint16_t kSendPin = IR_TX_PIN;
static constexpr uint16_t kKhz     = IR_DEFAULT_KHZ;

static constexpr int16_t kToolbarY = 20;
static constexpr int16_t kToolbarH = 16;
static constexpr int16_t kIconSize = 16;

static constexpr int kIrToolbarBottom = 36;
static constexpr int kIrToolbarGap = 8;
static constexpr int kIrBoxHeaderH = 15;
static constexpr int kIrStatusY = kIrToolbarBottom + kIrToolbarGap;
static constexpr int kIrStatusBoxH = 91;
static constexpr int kIrLogGap = 4;
static constexpr int kIrLogBoxH = 49;
static constexpr int kIrLogBoxTop = kIrStatusY + kIrStatusBoxH + kIrLogGap;
static constexpr int kIrLogStartY = kIrLogBoxTop + kIrBoxHeaderH;
static constexpr int kIrLogEndY = kIrLogBoxTop + kIrLogBoxH - 2;
static constexpr int kIrGraphTop = kIrLogBoxTop + kIrLogBoxH + 4;
static constexpr int kIrGraphMarginX = 6;
static constexpr int kIrLineHeight = 12;
static constexpr int kIrStatusLineCount = 6;
static constexpr int kIrStatusTextY = kIrStatusY + kIrBoxHeaderH;
static constexpr int kIrMaxLogLines = 48;
static constexpr uint16_t kIrPlotBg = 0x0842;
static constexpr uint16_t kIrGridColor = 0x2945;
static constexpr int kIrGridDivisions = 4;

struct IrPlotLayout {
  int graphTop = 0;
  int axisX = 0;
  int plotRight = 0;
  int plotTop = 0;
  int plotBottom = 0;
  int plotHeight = 0;
  int plotWidth = 0;
  bool valid = false;
};

static IrPlotLayout s_irPlot;
static bool s_irBoxesDrawn = false;
static bool s_irGraphChromeDrawn = false;
static String s_irLogBuffer[kIrMaxLogLines];
static uint16_t s_irLogColor[kIrMaxLogLines];
static int s_irLogIndex = 0;
static String s_irStatusLineText[kIrStatusLineCount];
static uint16_t s_irStatusLineColor[kIrStatusLineCount];
static bool s_irStatusStaticDrawn = false;
static uint32_t s_irLastStatusDrawMs = 0;

static constexpr uint16_t kMaxRawLen = 512;

static IRrecv s_recv(kRecvPin, kMaxRawLen + 1); // Mark 1.33 was library-default 100-timing buffer; s_raw already held 512
static bool s_irArmed = false; // Mark 1.22
static IRsend s_send(kSendPin);
static decode_results s_results;

static bool s_hasCapture = false;

static uint16_t s_raw[kMaxRawLen];
static uint16_t s_rawLen = 0;

static decode_type_t s_decodeType = decode_type_t::UNKNOWN;
static uint64_t s_value = 0;
static uint16_t s_bits = 0;

static uint8_t s_repeat = 1;
static bool s_autoTx = false;
static uint32_t s_autoIntervalMs = 450;
static uint32_t s_lastAutoMs = 0;

static bool s_uiDrawn = false;
static bool s_contentDirty = true;
static uint32_t s_lastActionMs = 0;
static bool s_captureUiDirty = false;
static uint32_t s_lastCaptureUiMs = 0;
static uint32_t s_lastWaveHash = 0;
static uint32_t s_lastStableHash = 0;

static bool s_hasParsedKey = false;
static uint64_t s_keyAddr = 0;
static uint64_t s_keyCmd  = 0;
static String s_keyText   = "";

static uint8_t s_waveZoomIdx = 0;
static uint32_t s_wavePanUs = 0;
static constexpr uint32_t kWaveZoomUs[] = {0, 100000, 50000, 20000, 10000};
static constexpr uint8_t kWaveZoomCount = 5;

static uint8_t  s_scope[240]{};
static uint16_t s_scopePos = 0;
static uint32_t s_lastScopeSampleUs = 0;
static uint32_t s_lastScopeDrawMs = 0;

static uint32_t waveformWindowUs(uint32_t totalUs) {
  const uint32_t w = kWaveZoomUs[s_waveZoomIdx % kWaveZoomCount];
  if (w == 0) return totalUs;
  return (totalUs < w) ? totalUs : w;
}

static const char* zoomLabel() {
  switch (s_waveZoomIdx % kWaveZoomCount) {
    case 0: return "FIT";
    case 1: return "100ms";
    case 2: return "50ms";
    case 3: return "20ms";
    default: return "10ms";
  }
}

static uint32_t irWaveTotalUs() {
  uint32_t total = 0;
  for (uint16_t i = 0; i < s_rawLen; i++) {
    total += s_raw[i];
  }
  return total;
}

static void irWaveClampPan() {
  const uint32_t total = irWaveTotalUs();
  const uint32_t window = waveformWindowUs(total);
  if (window == 0 || window >= total) {
    s_wavePanUs = 0;
    return;
  }
  const uint32_t maxPan = total - window;
  if (s_wavePanUs > maxPan) {
    s_wavePanUs = maxPan;
  }
}

static String irGraphTitle() {
  if (!s_hasCapture) {
    return "Live IR Scope";
  }
  String title = "Waveform " + String(zoomLabel());
  if (s_waveZoomIdx != 0 && s_wavePanUs > 0) {
    title += " @+" + String(s_wavePanUs / 1000) + "ms";
  }
  return title;
}

static void irDrawGraphChrome();
static void redrawWaveformPlotOnly();
static void irPrint(const String& text, uint16_t color, bool extraSpace);
static void irEnsurePlotLayout();
static void redrawGraphTitleOnly(bool captured);

static void irGraphRefreshWaveform() {
  if (!s_irPlot.valid) {
    irEnsurePlotLayout();
  }
  redrawGraphTitleOnly(true);
  redrawWaveformPlotOnly();
}

static void irWaveZoomIn() {
  if (!s_hasCapture) {
    return;
  }
  if (s_waveZoomIdx + 1 < kWaveZoomCount) {
    s_waveZoomIdx++;
  }
  irWaveClampPan();
  irGraphRefreshWaveform();
}

static void irWaveZoomOut() {
  if (!s_hasCapture) {
    return;
  }
  if (s_waveZoomIdx > 0) {
    s_waveZoomIdx--;
  }
  if (s_waveZoomIdx == 0) {
    s_wavePanUs = 0;
  }
  irWaveClampPan();
  irGraphRefreshWaveform();
}

static void irWaveCycleZoom() {
  if (!s_hasCapture) {
    return;
  }
  s_waveZoomIdx = (uint8_t)((s_waveZoomIdx + 1) % kWaveZoomCount);
  if (s_waveZoomIdx == 0) {
    s_wavePanUs = 0;
  }
  irWaveClampPan();
  irGraphRefreshWaveform();
}

static void irWavePanBy(int32_t deltaUs) {
  if (!s_hasCapture || s_waveZoomIdx == 0) {
    return;
  }
  const uint32_t total = irWaveTotalUs();
  const uint32_t window = waveformWindowUs(total);
  if (window == 0 || window >= total) {
    return;
  }
  const uint32_t maxPan = total - window;
  const int64_t next = (int64_t)s_wavePanUs + deltaUs;
  if (next <= 0) {
    s_wavePanUs = 0;
  } else if ((uint32_t)next >= maxPan) {
    s_wavePanUs = maxPan;
  } else {
    s_wavePanUs = (uint32_t)next;
  }
  irGraphRefreshWaveform();
}

static void irHandleGraphTouch(int x, int y) {
  if (!s_hasCapture || !s_irPlot.valid) {
    return;
  }
  if (x < s_irPlot.axisX || x > s_irPlot.plotRight ||
      y < s_irPlot.plotTop || y > s_irPlot.plotBottom) {
    return;
  }
  const uint32_t now = millis();
  if (now - s_lastActionMs < 220) {
    return;
  }

  const int plotW = s_irPlot.plotRight - s_irPlot.axisX;
  const int relX = x - s_irPlot.axisX;
  const uint32_t total = irWaveTotalUs();
  const uint32_t window = waveformWindowUs(total);
  const uint32_t panStep = (window / 4 > 1000U) ? (window / 4) : 1000U;

  if (relX < plotW / 3) {
    irWavePanBy(-(int32_t)panStep);
    irPrint("[*] Graph pan -", UI_DIM_TEXT, false);
  } else if (relX > (plotW * 2) / 3) {
    irWavePanBy((int32_t)panStep);
    irPrint("[*] Graph pan +", UI_DIM_TEXT, false);
  } else {
    irWaveCycleZoom();
    irPrint(String("[*] Zoom ") + zoomLabel(), UI_DIM_TEXT, false);
  }
  s_lastActionMs = now;
}

static void irEnsurePlotLayout() {
  const int screenW = tft.width();
  s_irPlot.graphTop = kIrGraphTop;
  s_irPlot.axisX = kIrGraphMarginX;
  s_irPlot.plotRight = screenW - kIrGraphMarginX;
  s_irPlot.plotTop = s_irPlot.graphTop + 12;
  s_irPlot.plotBottom = irContentBottom() - 13;
  s_irPlot.plotHeight = s_irPlot.plotBottom - s_irPlot.plotTop;
  s_irPlot.plotWidth = s_irPlot.plotRight - s_irPlot.axisX;
  s_irPlot.valid = s_irPlot.plotWidth >= 32 && s_irPlot.plotHeight >= 10;
}

static String irFitStatusText(const String& text) {
  const int maxWidth = tft.width() - 16;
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

static void irScrollLog() {
  for (int i = 0; i < kIrMaxLogLines - 1; i++) {
    s_irLogBuffer[i] = s_irLogBuffer[i + 1];
    s_irLogColor[i] = s_irLogColor[i + 1];
  }
}

static int irLogVisibleLines() {
  const int h = kIrLogEndY - kIrLogStartY;
  if (h <= 0 || kIrLineHeight <= 0) {
    return 1;
  }
  return h / kIrLineHeight;
}

static void irRedrawActivityLog() {
  const int visible = irLogVisibleLines();
  tft.fillRect(8, kIrLogStartY, tft.width() - 16, kIrLogEndY - kIrLogStartY, TFT_BLACK);
  if (visible <= 0 || s_irLogIndex <= 0) {
    return;
  }

  const int start = (s_irLogIndex > visible) ? (s_irLogIndex - visible) : 0;
  for (int row = 0; row < visible; row++) {
    const int bufIndex = start + row;
    if (bufIndex >= s_irLogIndex) {
      break;
    }
    if (s_irLogBuffer[bufIndex].length() == 0) {
      continue;
    }
    const int yPos = kIrLogStartY + row * kIrLineHeight;
    tft.setTextSize(1);
    tft.setTextColor(s_irLogColor[bufIndex], FEATURE_BG);
    tft.setCursor(8, yPos);
    tft.print(irFitStatusText(s_irLogBuffer[bufIndex])); // Mark 1.24 no clip
  }
}

static void irPrint(const String& text, uint16_t color, bool extraSpace = false) {
  if (s_irLogIndex >= kIrMaxLogLines) {
    irScrollLog();
    s_irLogIndex = kIrMaxLogLines - 1;
  }

  s_irLogBuffer[s_irLogIndex] = text;
  s_irLogColor[s_irLogIndex] = color;
  s_irLogIndex++;

  if (extraSpace && s_irLogIndex < kIrMaxLogLines) {
    s_irLogBuffer[s_irLogIndex] = "";
    s_irLogColor[s_irLogIndex] = UI_TEXT;
    s_irLogIndex++;
  }

  irRedrawActivityLog();
}

static void irDrawStatusLine(int line, const String& text, uint16_t color) {
  const int y = kIrStatusTextY + line * kIrLineHeight;
  const String fitted = irFitStatusText(text);
  tft.fillRect(8, y, tft.width() - 16, kIrLineHeight, TFT_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(color, FEATURE_BG);
  tft.setCursor(8, y);
  tft.print(fitted);
}

static void irDrawStatusLineIfChanged(int line, const String& text, uint16_t color) {
  if (line < 0 || line >= kIrStatusLineCount) {
    return;
  }
  if (s_irStatusLineText[line] == text && s_irStatusLineColor[line] == color) {
    return;
  }
  s_irStatusLineText[line] = text;
  s_irStatusLineColor[line] = color;
  irDrawStatusLine(line, text, color);
}

static void irDrawTextBoxes() {
  tft.fillRect(0, kIrStatusY - 2, tft.width(), kIrGraphTop - kIrStatusY + 2, TFT_BLACK);
  tft.drawFastHLine(0, 19, tft.width(), UI_LINE);
  tft.drawRoundRect(4, kIrStatusY, tft.width() - 8, kIrStatusBoxH, 3, UI_LINE);
  tft.drawRoundRect(4, kIrLogBoxTop, tft.width() - 8, kIrLogBoxH, 3, UI_LINE);
  tft.setTextSize(1);
  tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
  tft.drawString("Signal Status", 8, kIrStatusY + 3);
  tft.drawString("Activity", 8, kIrLogBoxTop + 3);
  s_irBoxesDrawn = true;
}

static void irDrawStaticStatusLines() {
  if (s_irStatusStaticDrawn) {
    return;
  }
  irDrawStatusLineIfChanged(5, "Carrier: " + String(kKhz) + " kHz IR", UI_DIM_TEXT);
  s_irStatusStaticDrawn = true;
}

static void irUpdateGraphHintLine() {
  if (s_hasCapture) {
    irDrawStatusLineIfChanged(5, "Graph: +/- zoom  tap L/R pan", UI_DIM_TEXT);
  } else {
    s_irStatusLineText[5] = "";
    s_irStatusLineColor[5] = 0;
    irDrawStatusLineIfChanged(5, "Carrier: " + String(kKhz) + " kHz IR", UI_DIM_TEXT);
  }
}

static void irUpdateStatusPanel(bool force = false) {
  const uint32_t now = millis();
  if (!force && now - s_irLastStatusDrawMs < 120) {
    return;
  }
  s_irLastStatusDrawMs = now;

  irDrawStaticStatusLines();
  irDrawStatusLineIfChanged(4, "Repeat: " + String((unsigned)s_repeat) +
                            "   Auto: " + String(s_autoTx ? "ON" : "OFF"),
                            s_autoTx ? UI_WARN : UI_DIM_TEXT);

  if (!s_hasCapture) {
    irDrawStatusLineIfChanged(0, "State: Listening", UI_WARN);
    irDrawStatusLineIfChanged(1, "Type: --", UI_DIM_TEXT);
    irDrawStatusLineIfChanged(2, "Key: --", UI_DIM_TEXT);
    irDrawStatusLineIfChanged(3, "Raw: --", UI_DIM_TEXT);
    irUpdateGraphHintLine();
    return;
  }

  irDrawStatusLineIfChanged(0, "State: Captured", UI_OK);
  irDrawStatusLineIfChanged(1, "Type: " + String(typeToString(s_decodeType)), UI_TEXT);
  String keyLine = s_keyText;
  if (keyLine.length() > 28) {
    keyLine = keyLine.substring(0, 28);
  }
  irDrawStatusLineIfChanged(2, "Key: " + keyLine, UI_TEXT);
  irDrawStatusLineIfChanged(3, "Raw: " + String((unsigned)s_rawLen) +
                            " pulses  Bits: " + String((unsigned)s_bits), UI_TEXT);
  irUpdateGraphHintLine();
}

static void irDrawGraphGrid() {
  for (int g = 1; g < kIrGridDivisions; g++) {
    const int gy = s_irPlot.plotTop + ((s_irPlot.plotHeight * g) + (kIrGridDivisions / 2)) / kIrGridDivisions;
    tft.drawFastHLine(s_irPlot.axisX + 1, gy, s_irPlot.plotWidth - 2, kIrGridColor);
  }
  for (int v = 1; v < kIrGridDivisions; v++) {
    const int vx = s_irPlot.axisX + ((s_irPlot.plotWidth * v) + (kIrGridDivisions / 2)) / kIrGridDivisions;
    tft.drawFastVLine(vx, s_irPlot.plotTop + 1, s_irPlot.plotHeight - 2, kIrGridColor);
  }
}

static void irDrawGraphChrome() {
  irEnsurePlotLayout();
  if (!s_irPlot.valid) {
    return;
  }

  const int screenW = tft.width();
  const int graphBottom = irContentBottom() - 2;
  tft.fillRect(0, kIrGraphTop, screenW, graphBottom - kIrGraphTop + 2, TFT_BLACK);
  tft.fillRect(s_irPlot.axisX, s_irPlot.plotTop, s_irPlot.plotWidth, s_irPlot.plotHeight, kIrPlotBg);
  irDrawGraphGrid();
  tft.drawRect(s_irPlot.axisX, s_irPlot.plotTop, s_irPlot.plotWidth, s_irPlot.plotHeight, UI_LINE);

  tft.setTextSize(1);
  tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
  if (s_hasCapture) {
    const String title = irGraphTitle();
    tft.drawString(title, (screenW - tft.textWidth(title)) / 2, s_irPlot.graphTop + 2);
  } else {
    tft.drawString("Live IR Scope", (screenW - 66) / 2, s_irPlot.graphTop + 2);
  }

  s_irGraphChromeDrawn = true;
}

static void irResetUiState() {
  s_irBoxesDrawn = false;
  s_irGraphChromeDrawn = false;
  s_irPlot.valid = false;
  s_irStatusStaticDrawn = false;
  s_irLastStatusDrawMs = 0;
  s_waveZoomIdx = 0;
  s_wavePanUs = 0;
  s_irLogIndex = 0;
  for (int i = 0; i < kIrMaxLogLines; i++) {
    s_irLogBuffer[i] = "";
    s_irLogColor[i] = 0;
  }
  for (int i = 0; i < kIrStatusLineCount; i++) {
    s_irStatusLineText[i] = "";
    s_irStatusLineColor[i] = 0;
  }
}

static void redrawGraphTitleOnly(bool captured) {
  (void)captured;
  if (s_irGraphChromeDrawn) {
    const int screenW = tft.width();
    tft.fillRect(0, s_irPlot.graphTop, screenW, 12, TFT_BLACK);
    tft.setTextSize(1);
    tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
    if (s_hasCapture) {
      const String title = irGraphTitle();
      tft.drawString(title, (screenW - tft.textWidth(title)) / 2, s_irPlot.graphTop + 2);
    } else {
      tft.drawString("Live IR Scope", (screenW - 66) / 2, s_irPlot.graphTop + 2);
    }
  }
}

static void redrawScopePlotOnly() {
  if (!s_irGraphChromeDrawn) {
    return;
  }
  if (!s_irPlot.valid) {
    irEnsurePlotLayout();
  }
  if (!s_irPlot.valid) {
    return;
  }

  const int px0 = s_irPlot.axisX + 1;
  const int py0 = s_irPlot.plotTop + 1;
  const int pw  = s_irPlot.plotWidth - 2;
  const int ph  = s_irPlot.plotHeight - 2;

  tft.startWrite();
  tft.fillRect(px0, py0, pw, ph, kIrPlotBg);

  const int highY = py0 + 8;
  const int lowY  = py0 + ph - 9;

  for (int x = 0; x < pw && x < 240; x++) {
    uint16_t idx = (uint16_t)((s_scopePos + x) % 240);
    bool levelHigh = (s_scope[idx] != 0);
    int y = levelHigh ? highY : lowY;
    tft.drawPixel(px0 + x, y, levelHigh ? 0xB721 : 0xFBE4); // Mark 1.31 upstream mark/space
    if (x > 0) {
      uint16_t pidx = (uint16_t)((s_scopePos + x - 1) % 240);
      bool prevHigh = (s_scope[pidx] != 0);
      int py = prevHigh ? highY : lowY;
      if (py != y) {
        tft.drawFastVLine(px0 + x, highY, (lowY - highY + 1), 0xB721);
      }
    }
  }
  irDrawGraphGrid(); // Mark 1.31 grid over plot (was erased by fill)
  tft.endWrite();
}

static void redrawWaveformPlotOnly() {
  if (!s_irGraphChromeDrawn) {
    return;
  }
  if (!s_irPlot.valid) {
    irEnsurePlotLayout();
  }
  if (!s_irPlot.valid) {
    return;
  }

  const int px0 = s_irPlot.axisX + 1;
  const int py0 = s_irPlot.plotTop + 1;
  const int pw  = s_irPlot.plotWidth - 2;
  const int ph  = s_irPlot.plotHeight - 2;

  const uint16_t colGridMajor = UI_LINE;
  const uint16_t colGridMinor = kIrGridColor;
  const uint16_t colMark      = 0xB721; // Mark 1.31 upstream
  const uint16_t colSpace     = 0xFBE4;
  const uint16_t colText      = UI_DIM_TEXT;

  tft.startWrite();
  tft.fillRect(px0, py0, pw, ph, kIrPlotBg);

  const int labelY = py0 + ph - 10;
  const int highY = py0 + 10;
  const int lowY  = py0 + ph - 18;

  const uint32_t totalUs = irWaveTotalUs();
  if (totalUs == 0 || s_rawLen == 0) {
    tft.endWrite();
    return;
  }

  const uint32_t windowUs = waveformWindowUs(totalUs);
  if (windowUs == 0) {
    tft.endWrite();
    return;
  }

  const uint32_t panUs = s_wavePanUs;
  const uint32_t viewEnd = panUs + windowUs;

  auto tickPxFor = [&](uint32_t tickUs) -> int {
    if (tickUs == 0) return 9999;
    return (int)((tickUs * (uint32_t)pw) / windowUs);
  };

  uint32_t tickUs = 2000;
  if (windowUs > 80000) tickUs = 10000;
  else if (windowUs > 30000) tickUs = 5000;
  else if (windowUs > 15000) tickUs = 5000;

  while (tickPxFor(tickUs) < 10 && tickUs < 50000) tickUs *= 2;

  uint32_t majorEvery = 1;
  while (tickPxFor((uint32_t)(tickUs * majorEvery)) < 36 && majorEvery < 16) majorEvery *= 2;

  tft.setTextFont(1);
  tft.setTextColor(colText, kIrPlotBg);
  int lastLabelRight = -10000;

  for (uint32_t t = 0, n = 0; t <= windowUs; t += tickUs, n++) {
    int x = px0 + (int)((t * (uint32_t)pw) / windowUs);
    if (x < px0 || x >= (px0 + pw)) continue;

    const bool isMajor = (n % majorEvery) == 0;
    tft.drawFastVLine(x, py0, ph, (t == 0) ? colGridMajor : (isMajor ? colGridMajor : colGridMinor));

    if (!isMajor) continue;

    uint32_t ms = (t + panUs) / 1000;
    char buf[10];
    snprintf(buf, sizeof(buf), "%lums", (unsigned long)ms);
    int tw = tft.textWidth(buf, 1);
    int lx = x - (tw / 2);
    if (lx < px0) lx = px0;
    if (lx + tw > (px0 + pw)) lx = (px0 + pw) - tw;

    if (lx <= lastLabelRight) continue;
    tft.setCursor(lx, labelY);
    tft.print(buf);
    lastLabelRight = lx + tw + 2;
  }

  bool isMark = true;
  uint32_t tUs = 0;

  for (uint16_t i = 0; i < s_rawLen; i++) {
    const uint32_t segStart = tUs;
    const uint32_t segEnd = tUs + s_raw[i];
    tUs = segEnd;

    if (segEnd <= panUs) {
      isMark = !isMark;
      continue;
    }
    if (segStart >= viewEnd) {
      break;
    }

    const uint32_t clipStart = (segStart < panUs) ? panUs : segStart;
    const uint32_t clipEnd = (segEnd > viewEnd) ? viewEnd : segEnd;

    int x1 = px0 + (int)(((clipStart - panUs) * (uint32_t)pw) / windowUs);
    int x2 = px0 + (int)(((clipEnd - panUs) * (uint32_t)pw) / windowUs);
    if (x1 < px0) x1 = px0;
    if (x2 > px0 + pw) x2 = px0 + pw;

    const int y = isMark ? highY : lowY;
    const uint16_t c = isMark ? colMark : colSpace;

    if (x2 > x1) {
      tft.drawFastHLine(x1, y, x2 - x1, c);
      tft.drawFastHLine(x1, y + (isMark ? 1 : -1), x2 - x1, c);
    } else {
      tft.drawPixel(x1, y, c);
    }

    if (x2 != x1) {
      tft.drawFastVLine(x2, highY, (lowY - highY + 1), colGridMinor);
    }

    isMark = !isMark;
  }
  irDrawGraphGrid(); // Mark 1.31 grid redraw after plot
  tft.endWrite();
}

static void redrawCapturedDetailsOnly() {
  irUpdateStatusPanel(true);
  redrawGraphTitleOnly(true);
  redrawWaveformPlotOnly();
}

static const char* kRandomNames[] = {
  "TV", "AC", "Lamp", "Fan", "Receiver", "Projector", "Power", "Mute", "VolUp", "VolDn"
};

static uint32_t hashWaveform() {

  uint32_t h = 2166136261u;
  auto mix = [&](uint32_t v) {
    h ^= v;
    h *= 16777619u;
  };
  mix((uint32_t)s_rawLen);
  mix((uint32_t)s_decodeType);
  mix((uint32_t)s_bits);
  mix((uint32_t)s_value);
  mix((uint32_t)(s_value >> 32));
  const uint16_t n = (s_rawLen < 32) ? s_rawLen : 32;
  for (uint16_t i = 0; i < n; i++) mix((uint32_t)s_raw[i]);
  return h;
}

static void tryReplay();
static void saveCapture();
static void runUI();
static void irRestoreChrome();

static void irRestoreChrome() {
  currentBatteryVoltage = readBatteryVoltage();
  drawStatusBar(currentBatteryVoltage, true);

  s_uiDrawn = false;
  s_irBoxesDrawn = false;
  s_irGraphChromeDrawn = false;
  s_irStatusStaticDrawn = false;
  for (int i = 0; i < kIrStatusLineCount; i++) {
    s_irStatusLineText[i] = "";
    s_irStatusLineColor[i] = 0;
  }

  runUI();
  irDrawTextBoxes();
  irEnsurePlotLayout();
  irDrawGraphChrome();
  irUpdateStatusPanel(true);

  irRedrawActivityLog();

  if (s_hasCapture) {
    redrawWaveformPlotOnly();
  } else {
    redrawScopePlotOnly();
  }

  irRedrawNavChrome();
  tft.drawFastHLine(0, kToolbarY, 240, UI_LINE);
  tft.drawFastHLine(0, kToolbarY + kToolbarH, 240, UI_LINE);
}

static String getUserInputName() {
  OnScreenKeyboardConfig cfg;
  cfg.titleLine1      = "[!] Name this IR capture";
  cfg.titleLine2      = "(max 15 chars, ^ caps, # sym)";
  osKeyboardUseStandardLayout(cfg);
  cfg.maxLen          = 15;
  cfg.shuffleNames    = kRandomNames;
  cfg.shuffleCount    = (uint8_t)(sizeof(kRandomNames) / sizeof(kRandomNames[0]));
  cfg.buttonsY        = 195;
  cfg.backLabel       = "Back";
  cfg.middleLabel     = "Shuffle";
  cfg.okLabel         = "OK";
  cfg.enableShuffle   = true;
  cfg.requireNonEmpty = true;
  cfg.emptyErrorMsg   = "Name cannot be empty!";

  OnScreenKeyboardResult r = showOnScreenKeyboard(cfg, "");
  irRestoreChrome();
  if (!r.accepted) {
    return "";
  }
  return r.text;
}

namespace {
  static constexpr const char* IR_DIR = "/ir";
  static constexpr const char* IR_FILE_PREFIX = "/ir/ir_";
  static constexpr uint32_t IR_MAGIC = 0x31525249;

  struct __attribute__((packed)) IrCaptureHeader {
    uint32_t magic;
    uint16_t version;
    uint16_t khz;
    uint16_t rawLen;
    uint8_t  decodeType;
    uint8_t  reserved;
    uint16_t bits;
    uint64_t value;
    char     name[16];
  };

  static bool irEnsureDir(const char* dirPath) {
    if (SD.exists(dirPath)) return true;
    if (SD.mkdir(dirPath)) return true;
    if (dirPath && dirPath[0] == '/') return SD.mkdir(dirPath + 1);
    return false;
  }

  static bool makeNextIrPath(String& outPath) {
    char buf[32];
    for (uint16_t i = 0; i < 10000; i++) {
      snprintf(buf, sizeof(buf), "%s%04u.bin", IR_FILE_PREFIX, (unsigned)i);
      if (!SD.exists(buf)) { outPath = String(buf); return true; }
    }
    return false;
  }
}

static void updateDisplay() {
  if (!s_irBoxesDrawn) {
    irDrawTextBoxes();
    irRedrawActivityLog();
  }
  irUpdateStatusPanel(true);

  if (!s_irGraphChromeDrawn) {
    irDrawGraphChrome();
    if (!s_hasCapture) {
      redrawScopePlotOnly();
    } else {
      redrawWaveformPlotOnly();
    }
  }
}

static void handleTouchNavButtons() {
  if (!featureHasTouchNavBar()) {
    return;
  }

  if (isTouchNavButtonPressedEdge(BTN_LEFT)) {
    soundPlay(SoundFx::Move); // Mark 1.33 click
    s_autoTx = false;
    if (s_repeat > 1) s_repeat--;
    s_contentDirty = true;
    irUpdateStatusPanel(true);
  }
  if (isTouchNavButtonPressedEdge(BTN_RIGHT)) {
    soundPlay(SoundFx::Move); // Mark 1.33 click
    s_autoTx = false;
    if (s_repeat < 10) s_repeat++;
    s_contentDirty = true;
    irUpdateStatusPanel(true);
  }
  if (isTouchNavButtonPressedEdge(BTN_UP)) {
    s_autoTx = false;
    if (s_hasCapture) tryReplay();
  }
  if (isTouchNavButtonPressedEdge(BTN_DOWN)) {
    if (s_hasCapture) saveCapture();
  }
}

static void runUI() {
  static constexpr int kIconBackX = 10;
  static constexpr int kIconZoomOutX = 130;
  static constexpr int kIconZoomInX = 170;
  static constexpr int kIconAutoX = 210;
  static int iconY = kToolbarY;

  if (!s_uiDrawn) {
    tft.fillRect(0, kToolbarY, 160, kToolbarH, UI_FG);
    tft.setTextColor(UI_TEXT, UI_FG);
    tft.setCursor(35, kToolbarY + 4);
    tft.print("IR Record");

    tft.drawFastHLine(0, 19, 240, UI_LINE);
    tft.fillRect(160, kToolbarY, 80, kToolbarH, UI_FG);

    tft.drawBitmap(kIconBackX, iconY, bitmap_icon_go_back, kIconSize, kIconSize, UI_ICON);
    if (s_hasCapture) {
      tft.drawBitmap(kIconZoomOutX, iconY, bitmap_icon_sort_down_minus, kIconSize, kIconSize, UI_ICON);
      tft.drawBitmap(kIconZoomInX, iconY, bitmap_icon_sort_up_plus, kIconSize, kIconSize, UI_ICON);
    }
    tft.drawBitmap(kIconAutoX, iconY, bitmap_icon_random, kIconSize, kIconSize, UI_ICON);

    tft.drawFastHLine(0, kToolbarY + kToolbarH, 240, UI_LINE);
    s_uiDrawn = true;
  }

  static unsigned long lastAnimationTime = 0;
  static int animationState = 0;
  static int activeIcon = -1;

  if (animationState > 0 && millis() - lastAnimationTime >= 150) {
    if (animationState == 1) {
      switch (activeIcon) {
        case 0:
          soundPlay(SoundFx::Move); // Mark 1.33 click
          irWaveZoomOut();
          irPrint("[*] Zoom " + String(zoomLabel()), UI_DIM_TEXT, false);
          break;
        case 1:
          soundPlay(SoundFx::Move); // Mark 1.33 click
          irWaveZoomIn();
          irPrint("[*] Zoom " + String(zoomLabel()), UI_DIM_TEXT, false);
          break;
        case 2:
          if (s_hasCapture) {
            s_autoTx = !s_autoTx;
            soundPlay(s_autoTx ? SoundFx::ToggleOn : SoundFx::ToggleOff); // Mark 1.33 click
            s_lastAutoMs = 0;
            s_contentDirty = true;
            irPrint(String("[*] Auto ") + (s_autoTx ? "ON" : "OFF"), s_autoTx ? UI_WARN : UI_DIM_TEXT, false);
            irUpdateStatusPanel(true);
          } else {
            irPrint("[!] No capture for auto", UI_DIM_TEXT, false);
          }
          break;
        default:
          break;
      }
      if (activeIcon == 0) {
        tft.drawBitmap(kIconZoomOutX, iconY, bitmap_icon_sort_down_minus, kIconSize, kIconSize, UI_ICON);
      } else if (activeIcon == 1) {
        tft.drawBitmap(kIconZoomInX, iconY, bitmap_icon_sort_up_plus, kIconSize, kIconSize, UI_ICON);
      } else if (activeIcon == 2) {
        tft.drawBitmap(kIconAutoX, iconY, bitmap_icon_random, kIconSize, kIconSize, UI_ICON);
      }
      animationState = 0;
      activeIcon = -1;
    }
    lastAnimationTime = millis();
  }

  static unsigned long lastTouchCheck = 0;
  const unsigned long touchCheckInterval = 50;

  if (millis() - lastTouchCheck >= touchCheckInterval) {
    int x, y;
    if (feature_active && readTouchXY(x, y)) {
      if (y > kToolbarY && y < (kToolbarY + kToolbarH)) {
        if (x > kIconBackX && x < (kIconBackX + kIconSize)) {
          feature_exit_requested = true;
        } else if (s_hasCapture && x > kIconZoomOutX && x < (kIconZoomOutX + kIconSize) && animationState == 0) {
          tft.drawBitmap(kIconZoomOutX, iconY, bitmap_icon_sort_down_minus, kIconSize, kIconSize, TFT_BLACK);
          animationState = 1;
          activeIcon = 0;
          lastAnimationTime = millis();
        } else if (s_hasCapture && x > kIconZoomInX && x < (kIconZoomInX + kIconSize) && animationState == 0) {
          tft.drawBitmap(kIconZoomInX, iconY, bitmap_icon_sort_up_plus, kIconSize, kIconSize, TFT_BLACK);
          animationState = 1;
          activeIcon = 1;
          lastAnimationTime = millis();
        } else if (x > kIconAutoX && x < (kIconAutoX + kIconSize) && animationState == 0) {
          tft.drawBitmap(kIconAutoX, iconY, bitmap_icon_random, kIconSize, kIconSize, TFT_BLACK);
          animationState = 1;
          activeIcon = 2;
          lastAnimationTime = millis();
        }
      }
    }
    lastTouchCheck = millis();
  }
}

static void tryReplay() {
  if (!s_hasCapture || s_rawLen == 0) return;

  s_recv.disableIRIn();
  irPrint("[!] Sending...", UI_TEXT, false);
  irDrawStatusLineIfChanged(0, "State: Sending", UI_WARN);

  for (uint8_t i = 0; i < s_repeat; i++) {
    soundPlay(SoundFx::IrSend); s_send.sendRaw(s_raw, s_rawLen, kKhz);  // Mark 1.27
    delay(35);
  }

  if (!s_autoTx) {
    irPrint("[+] Send done", UI_WARN, false);
  }

  delay(50);
  s_recv.enableIRIn();
  s_lastActionMs = millis();
  irUpdateStatusPanel(true);
}

static void saveCapture() {
  if (!s_hasCapture || s_rawLen == 0) {
    showNotification("IR", "No capture to save yet.");
    return;
  }
  if (!isSDCardAvailable()) {
    showNotification("IR", "SD not available.");
    return;
  }
  if (!irEnsureDir(IR_DIR)) {
    showNotification("IR", "Cannot create /ir");
    return;
  }

  String name = getUserInputName();
  if (name.length() == 0) {
    return;
  }

  irPrint("[!] Saving...", UI_TEXT, false);

  String path;
  if (!makeNextIrPath(path)) {
    showNotification("IR", "Too many files in /ir");
    return;
  }

  IrCaptureHeader h{};
  h.magic = IR_MAGIC;
  h.version = 1;
  h.khz = kKhz;
  h.rawLen = s_rawLen;
  h.decodeType = (uint8_t)s_decodeType;
  h.reserved = 0;
  h.bits = s_bits;
  h.value = s_value;
  memset(h.name, 0, sizeof(h.name));
  strncpy(h.name, name.c_str(), sizeof(h.name) - 1);

  File f = SD.open(path, FILE_WRITE);
  if (!f) {
    showNotification("IR", "Open file failed");
    return;
  }
  bool ok = true;
  ok = ok && (f.write((const uint8_t*)&h, sizeof(h)) == sizeof(h));
  ok = ok && (f.write((const uint8_t*)s_raw, (size_t)s_rawLen * sizeof(uint16_t)) == (size_t)s_rawLen * sizeof(uint16_t));
  f.close();

  if (!ok) {
    showNotification("IR", "Write failed");
    return;
  }

  irPrint("[+] Saved " + name, UI_OK, false);
  soundPlay(SoundFx::Success); // Mark 1.33
}

static bool extractHexAfterLabel(const String& s, const char* label, uint64_t& out) {
  int li = s.indexOf(label);
  if (li < 0) return false;
  int ox = s.indexOf("0x", li);
  if (ox < 0) return false;
  int i = ox + 2;
  uint64_t v = 0;
  bool any = false;
  while (i < (int)s.length()) {
    char c = s[i];
    uint8_t d;
    if (c >= '0' && c <= '9') d = (uint8_t)(c - '0');
    else if (c >= 'a' && c <= 'f') d = (uint8_t)(10 + c - 'a');
    else if (c >= 'A' && c <= 'F') d = (uint8_t)(10 + c - 'A');
    else break;
    any = true;
    v = (v << 4) | d;
    i++;
  }
  if (!any) return false;
  out = v;
  return true;
}

static uint32_t stableHash() {

  if (!s_hasParsedKey) return hashWaveform();
  uint32_t h = 2166136261u;
  auto mix = [&](uint32_t v) { h ^= v; h *= 16777619u; };
  mix((uint32_t)s_decodeType);
  mix((uint32_t)s_bits);
  mix((uint32_t)s_keyAddr);
  mix((uint32_t)(s_keyAddr >> 32));
  mix((uint32_t)s_keyCmd);
  mix((uint32_t)(s_keyCmd >> 32));
  return h;
}

static void pollCapture() {
  if (s_recv.decode(&s_results)) {

    const uint16_t rawlen = s_results.rawlen;
    const uint16_t want = (rawlen > 1) ? (rawlen - 1) : 0;

    if (want == 0 || want > kMaxRawLen) {
      if (want > kMaxRawLen) {
        // Overflow was silent: user saw nothing happen. Say so,
        // throttled so a long/repeating signal cannot flood the log.
        static uint32_t s_lastOverflowMs = 0;
        const uint32_t now = millis();
        if (now - s_lastOverflowMs >= 2000) {
          s_lastOverflowMs = now;
          irPrint("[!] Signal too long (>512 pulses)", UI_WARN, false);
          irPrint("[!] Not captured - try a shorter key", UI_DIM_TEXT, false);
          soundPlay(SoundFx::Error);
        }
      }
      s_recv.resume();
      return;
    }

    const bool hadCapture = s_hasCapture;

    const bool allOnes =
        (s_results.value == 0xFFFFFFFFULL) ||
        (s_results.value == 0xFFFFULL) ||
        (s_results.value == 0xFFFFFFFFFFFFFFFFULL);
    const bool shortFrame = (want > 0 && want < 12);
    const bool looksLikeRepeat =
        hadCapture && ((shortFrame) || (allOnes && s_results.decode_type == s_decodeType));
    if (looksLikeRepeat) {
      s_recv.resume();
      return;
    }

    for (uint16_t i = 1; i < rawlen; i++) {

      s_raw[i - 1] = s_results.rawbuf[i] * kRawTick;
    }
    s_rawLen = want;

    s_decodeType = s_results.decode_type;
    s_value = s_results.value;
    s_bits = s_results.bits;

    s_hasParsedKey = false;
    s_keyAddr = 0;
    s_keyCmd = 0;
    s_keyText = "";
    {
      String human = resultToHumanReadableBasic(&s_results);
      uint64_t addr = 0, cmd = 0;
      const bool hasAddr = extractHexAfterLabel(human, "Address", addr) || extractHexAfterLabel(human, "Addr", addr);
      const bool hasCmd  = extractHexAfterLabel(human, "Command", cmd)  || extractHexAfterLabel(human, "Cmd", cmd);
      if (hasAddr && hasCmd) {
        s_hasParsedKey = true;
        s_keyAddr = addr;
        s_keyCmd  = cmd;
        s_keyText = String(typeToString(s_decodeType)) + " A:0x" + uint64ToString(addr, 16) + " C:0x" + uint64ToString(cmd, 16);
      } else {

        s_keyText = String(typeToString(s_decodeType)) + " V:0x" + uint64ToString(s_value, 16);
      }
    }

    s_hasCapture = true;
    soundPlay(SoundFx::Capture); // Mark 1.29 IR capture was silent

    const uint32_t newHash = stableHash();

    if (!hadCapture) {
      s_contentDirty = true;
      s_irGraphChromeDrawn = false;
      s_uiDrawn = false;
      s_waveZoomIdx = 0;
      s_wavePanUs = 0;
      irPrint("[+] Signal captured", UI_OK, false);
      s_lastWaveHash = newHash;
      s_lastStableHash = newHash;
    } else {
      if (newHash != s_lastStableHash) {
        s_lastStableHash = newHash;
        const uint32_t now = millis();
        if (s_lastCaptureUiMs == 0 || (now - s_lastCaptureUiMs) >= 150) {
          s_captureUiDirty = true;
          s_lastCaptureUiMs = now;
        }
      }
    }

    s_recv.resume();
  }
}

void setup() {
  pauseBackgroundRadioTasks(); // Mark 1.33 like SubGHz: GPIO8/9 contention
  setTouchButtonInputEnabled(true);
  irSetCaptureNavLabels();
  s_repeat = 1;
  s_autoTx = false;
  s_lastAutoMs = 0;
  s_uiDrawn = false;
  s_contentDirty = true;
  s_lastActionMs = 0;

  pinMode(kRecvPin, INPUT_PULLUP);
  pinMode(kSendPin, OUTPUT);
  s_send.begin();
  if (!s_irArmed) { // Mark 1.22: never double-arm the RX ISR
    s_recv.enableIRIn();
    s_irArmed = true;
  }

  s_hasCapture = false;
  s_rawLen = 0;
  s_decodeType = decode_type_t::UNKNOWN;
  s_value = 0;
  s_bits = 0;

  irResetUiState();
  irClearBody(TFT_BLACK);
  currentBatteryVoltage = readBatteryVoltage();
  drawStatusBar(currentBatteryVoltage, true);
  runUI();
  irDrawTextBoxes();
  irEnsurePlotLayout();
  irDrawGraphChrome();
  irUpdateStatusPanel(true);
  irPrint("[+] IR Record ready (Switch 1 = IR)", UI_WARN, false); // Mark 1.30 exact switch
  irPrint("[*] Point remote and press", UI_DIM_TEXT, false);
  irRedrawNavChrome();
  s_contentDirty = false;
}

void exit() {
  // Mark 1.22: idempotent. Disarm RX ISR and hand GPIO9 (module CS)
  // back as OUTPUT/HIGH and GPIO8 (CE/GDO0) as INPUT, so the leaked
  // IR receiver cannot fight the RF HAT / touch after leaving.
  if (s_irArmed) {
    s_recv.disableIRIn();
    s_irArmed = false;
  }
#if defined(BOARD_NM_CYD_C5)
  pinMode(kSendPin, INPUT);            // GPIO8
  pinMode(kRecvPin, OUTPUT);           // GPIO9 = CS
  digitalWrite(kRecvPin, HIGH);
#endif
}

void loop() {

  if (feature_active && (feature_exit_requested || featureExitButtonPressed())) {
    feature_exit_requested = true;
    return;
  }

  maintainTouchNavBar();
  runUI();
  if (s_uiDrawn) {
    tft.drawFastHLine(0, kToolbarY, 240, UI_LINE);
    tft.drawFastHLine(0, kToolbarY + kToolbarH, 240, UI_LINE);
  }
  handleTouchNavButtons();

  pollCapture();

  if (s_hasCapture) {
    int x, y;
    if (readTouchXY(x, y)) {
      if (!s_irPlot.valid) {
        irEnsurePlotLayout();
      }
      irHandleGraphTouch(x, y);
    }
  }

  if (s_captureUiDirty && s_hasCapture) {
    redrawCapturedDetailsOnly();
    s_captureUiDirty = false;
  }

  if (!s_hasCapture) {
    uint32_t nowUs = micros();
    if (s_lastScopeSampleUs == 0) s_lastScopeSampleUs = nowUs;

    uint8_t steps = 0;
    while ((uint32_t)(nowUs - s_lastScopeSampleUs) >= 1000 && steps < 8) {
      s_lastScopeSampleUs += 1000;

      s_scope[s_scopePos] = (uint8_t)(digitalRead(kRecvPin) ? 1 : 0);
      s_scopePos = (uint16_t)((s_scopePos + 1) % 240);
      steps++;
    }

    uint32_t nowMs = millis();
    if (s_lastScopeDrawMs == 0) s_lastScopeDrawMs = nowMs;
    if ((uint32_t)(nowMs - s_lastScopeDrawMs) >= 80) {

      redrawScopePlotOnly();
      s_lastScopeDrawMs = nowMs;
    }
  }

  static unsigned long lastDebounceTime = 0;
  const unsigned long debounceDelay = 200;
  static bool prevLeft=false, prevRight=false, prevUp=false, prevDown=false;
  const bool leftPressed  = isPhysicalButtonPressed(BTN_LEFT);
  const bool rightPressed = isPhysicalButtonPressed(BTN_RIGHT);
  const bool upPressed    = isPhysicalButtonPressed(BTN_UP);
  const bool downPressed  = isPhysicalButtonPressed(BTN_DOWN);

  if (rightPressed && !prevRight && millis() - lastDebounceTime > debounceDelay) {
    s_autoTx = false;
    if (s_repeat < 10) s_repeat++;
    s_contentDirty = true;
    irUpdateStatusPanel(true);
    lastDebounceTime = millis();
  }
  if (leftPressed && !prevLeft && millis() - lastDebounceTime > debounceDelay) {
    s_autoTx = false;
    if (s_repeat > 1) s_repeat--;
    s_contentDirty = true;
    irUpdateStatusPanel(true);
    lastDebounceTime = millis();
  }
  if (upPressed && !prevUp && s_hasCapture && millis() - lastDebounceTime > debounceDelay) {
    s_autoTx = false;
    tryReplay();
    lastDebounceTime = millis();
  }
  if (downPressed && !prevDown && s_hasCapture && millis() - lastDebounceTime > debounceDelay) {
    saveCapture();
    lastDebounceTime = millis();
  }

  prevLeft = leftPressed;
  prevRight = rightPressed;
  prevUp = upPressed;
  prevDown = downPressed;

  if (s_autoTx && s_hasCapture) {
    uint32_t now = millis();
    if (s_lastAutoMs == 0 || (now - s_lastAutoMs) >= s_autoIntervalMs) {
      tryReplay();
      s_lastAutoMs = now;
    }
  }

  if (s_contentDirty) {
    currentBatteryVoltage = readBatteryVoltage();
    drawStatusBar(currentBatteryVoltage, false);
    runUI();
    updateDisplay();
    s_contentDirty = false;
  }

  delay(10);
}

}

namespace IRSavedProfile {

static constexpr const char* IR_DIR = "/ir";
static constexpr uint32_t IR_MAGIC = 0x31525249;

struct __attribute__((packed)) IrCaptureHeader {
  uint32_t magic;
  uint16_t version;
  uint16_t khz;
  uint16_t rawLen;
  uint8_t  decodeType;
  uint8_t  reserved;
  uint16_t bits;
  uint64_t value;
  char     name[16];
};

static bool uiDrawn = false;
static int yshift = 16;

static constexpr uint8_t ITEMS_PER_PAGE = 7;
static constexpr int LIST_X = 10;
static constexpr int LIST_W = 220;
static constexpr int HEADER_Y = 50;
static constexpr int HEADER_H = 14;
static constexpr int LIST_Y = HEADER_Y + HEADER_H + 2;
static constexpr int ROW_H  = 18;
static constexpr int UI_GAP_Y = 6;
static constexpr int DETAIL_LINE_H = 14;
static constexpr int DETAIL_LINE_GAP = 3;
static constexpr int DETAIL_LINE_STEP = DETAIL_LINE_H + DETAIL_LINE_GAP;
static constexpr int DETAIL_LINES = 4;
static constexpr int DETAIL_CONTENT_H = DETAIL_LINE_STEP * (DETAIL_LINES - 1) + DETAIL_LINE_H;
static constexpr int DETAIL_LABEL_X = LIST_X;
static constexpr int DETAIL_VALUE_X = 50;
static constexpr int DETAIL_COL2_LABEL_X = 130;
static constexpr int DETAIL_COL2_VALUE_X = 165;

static int profileBottomY() {
  return irContentBottom();
}

static int listBottomY() {
  return LIST_Y + (ITEMS_PER_PAGE * ROW_H);
}

static int detailsY() {
  const int areaTop = listBottomY();
  const int areaBottom = profileBottomY();
  const int areaH = areaBottom - areaTop;
  if (areaH <= DETAIL_CONTENT_H) {
    return areaTop + UI_GAP_Y;
  }
  return areaTop + (areaH - DETAIL_CONTENT_H) / 2;
}

static std::vector<String> irFiles;
static uint16_t irTotal = 0;
static uint16_t currentIndex = 0;
static String sdLastErr = "";

static String selectedPath = "";
static IrCaptureHeader selectedHeader{};
static bool selectedValid = false;

static uint16_t cachedPageStart = 0xFFFF;
static IrCaptureHeader cachedPage[ITEMS_PER_PAGE]{};
static bool cachedOk[ITEMS_PER_PAGE]{};
static bool cacheDirty = true;

static bool deleteArmed = false;
static uint32_t deleteArmUntilMs = 0;

static constexpr uint16_t kMaxRawLen2 = 512;
static uint16_t txRaw[kMaxRawLen2]{};

static IRsend irsend(IR_TX_PIN);
static void transmitProfile(uint16_t idx);
static void deleteProfile(uint16_t idx);

static bool endsWith(const String& s, const char* suf) {
  int sl = s.length();
  int tl = (int)strlen(suf);
  if (tl > sl) return false;
  return s.substring(sl - tl) == suf;
}

static String baseName(const String& path) {
  int slash = path.lastIndexOf('/');
  return (slash >= 0) ? path.substring(slash + 1) : path;
}

static bool readHeader(const String& path, IrCaptureHeader& out, String* errOut = nullptr) {
  File f = SD.open(path, FILE_READ);
  if (!f) { if (errOut) *errOut = "Open failed"; return false; }
  if (f.read((uint8_t*)&out, sizeof(out)) != (int)sizeof(out)) { f.close(); if (errOut) *errOut="Read hdr failed"; return false; }
  f.close();
  if (out.magic != IR_MAGIC || out.version != 1) { if (errOut) *errOut="Bad file"; return false; }
  out.name[15] = '\0';
  if (out.rawLen == 0 || out.rawLen > kMaxRawLen2) { if (errOut) *errOut="Bad rawLen"; return false; }
  if (out.khz == 0 || out.khz > 100) { if (errOut) *errOut="Bad khz"; return false; }
  return true;
}

static bool readRaw(const String& path, const IrCaptureHeader& h, uint16_t* outRaw, String* errOut = nullptr) {
  File f = SD.open(path, FILE_READ);
  if (!f) { if (errOut) *errOut = "Open failed"; return false; }

  if (!f.seek(sizeof(IrCaptureHeader))) { f.close(); if (errOut) *errOut="Seek failed"; return false; }
  const size_t want = (size_t)h.rawLen * sizeof(uint16_t);
  if (f.read((uint8_t*)outRaw, want) != (int)want) { f.close(); if (errOut) *errOut="Read raw failed"; return false; }
  f.close();
  return true;
}

static uint16_t pageStartForIndex(uint16_t idx) {
  return (uint16_t)((idx / ITEMS_PER_PAGE) * ITEMS_PER_PAGE);
}

static void refreshSdIndex(bool keepSelection = true) {
  String oldSel = keepSelection && irTotal > 0 ? irFiles[currentIndex] : String("");

  irFiles.clear();
  irTotal = 0;
  sdLastErr = "";

  if (!isSDCardAvailable()) {
    sdLastErr = "SD not available";
    currentIndex = 0;
    selectedValid = false;
    cacheDirty = true;
    return;
  }

  if (!SD.exists(IR_DIR)) {
    sdLastErr = "No /ir";
    currentIndex = 0;
    selectedValid = false;
    cacheDirty = true;
    return;
  }

  File d = SD.open(IR_DIR);
  if (!d) {
    sdLastErr = "Open /ir failed";
    currentIndex = 0;
    selectedValid = false;
    cacheDirty = true;
    return;
  }

  for (;;) {
    File f = d.openNextFile();
    if (!f) break;
    if (!f.isDirectory()) {
      String name = String(f.name());

      if (endsWith(name, ".bin") && (name.startsWith("ir_") || name.startsWith("/ir/ir_") || name.startsWith(String(IR_DIR) + "/ir_"))) {
        String full = name.startsWith("/") ? name : (String(IR_DIR) + "/" + name);
        irFiles.push_back(full);
      }
    }
    f.close();
  }
  d.close();

  if (irFiles.empty()) {
    sdLastErr = "No IR captures";
    currentIndex = 0;
    selectedValid = false;
    cacheDirty = true;
    return;
  }

  std::sort(irFiles.begin(), irFiles.end(), [](const String& a, const String& b) {
    return baseName(a) < baseName(b);
  });

  irTotal = (uint16_t)irFiles.size();

  if (keepSelection && oldSel.length()) {
    auto it = std::find(irFiles.begin(), irFiles.end(), oldSel);
    if (it != irFiles.end()) currentIndex = (uint16_t)std::distance(irFiles.begin(), it);
  }
  if (currentIndex >= irTotal) currentIndex = (uint16_t)(irTotal - 1);

  selectedValid = false;
  cacheDirty = true;
}

static bool loadSelected(String* errOut = nullptr) {
  if (irTotal == 0) { selectedValid = false; return false; }
  selectedPath = irFiles[currentIndex];
  IrCaptureHeader h{};
  if (!readHeader(selectedPath, h, errOut)) { selectedValid = false; return false; }
  selectedHeader = h;
  selectedValid = true;
  return true;
}

static void ensurePageCache() {
  if (irTotal == 0) return;
  uint16_t start = pageStartForIndex(currentIndex);
  if (!cacheDirty && cachedPageStart == start) return;
  cachedPageStart = start;
  for (uint8_t i = 0; i < ITEMS_PER_PAGE; i++) {
    cachedOk[i] = false;
    uint16_t idx = (uint16_t)(start + i);
    if (idx >= irTotal) continue;
    String err;
    cachedOk[i] = readHeader(irFiles[idx], cachedPage[i], &err);
    if (!cachedOk[i]) memset(&cachedPage[i], 0, sizeof(IrCaptureHeader));
  }
  cacheDirty = false;
}

static void drawHeaderLine() {
  tft.fillRect(LIST_X, HEADER_Y, LIST_W, HEADER_H, FEATURE_BG);
  tft.setCursor(LIST_X, HEADER_Y);
  tft.setTextColor(UI_ICON, FEATURE_BG);
  tft.printf("Profile %d/%d", (int)currentIndex + 1, (int)irTotal);
}

static void drawRow(uint16_t pageStart, uint8_t row) {
  uint16_t idx = (uint16_t)(pageStart + row);
  if (idx >= irTotal) return;
  bool isSel = (idx == currentIndex);
  int y = LIST_Y + (row * ROW_H);

  uint16_t bg = isSel ? UI_FG : FEATURE_BG;
  uint16_t fg = isSel ? UI_ICON : UI_TEXT;
  tft.fillRect(LIST_X, y, LIST_W, ROW_H - 1, bg);
  tft.setTextColor(fg, bg);
  tft.setCursor(LIST_X, y + 4);
  tft.printf("%2d. ", (int)idx + 1);

  if (cachedOk[row]) {
    char nameBuf[17];
    memcpy(nameBuf, cachedPage[row].name, 16);
    nameBuf[16] = '\0';
    String nm = String(nameBuf);
    if (nm.length() == 0) nm = baseName(irFiles[idx]);
    if (nm.length() > 10) nm = nm.substring(0, 10);
    tft.print(nm);

    decode_type_t dt = (decode_type_t)cachedPage[row].decodeType;
    String ty = String(typeToString(dt));
    if (ty.length() > 6) ty = ty.substring(0, 6);
    int tw = tft.textWidth(ty, 1);
    tft.setCursor(LIST_X + LIST_W - 4 - tw, y + 4);
    tft.print(ty);
  } else {
    tft.print("<?>");
  }
}

static void drawListPage(uint16_t pageStart) {
  ensurePageCache();
  tft.fillRect(LIST_X, LIST_Y, LIST_W, (ITEMS_PER_PAGE * ROW_H), FEATURE_BG);
  for (uint8_t row = 0; row < ITEMS_PER_PAGE; row++) {
    if ((uint16_t)(pageStart + row) >= irTotal) break;
    drawRow(pageStart, row);
  }
}

static void drawDetails() {
  const int dy = detailsY();
  const int gapTop = listBottomY();
  const int gapH = profileBottomY() - gapTop;
  if (gapH > 0) {
    tft.fillRect(LIST_X, gapTop, LIST_W, gapH, FEATURE_BG);
  }
  tft.drawFastHLine(LIST_X, listBottomY(), LIST_W, UI_LINE);

  String err;
  if (!selectedValid) loadSelected(&err);
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  if (!selectedValid) {
    tft.setCursor(DETAIL_LABEL_X, dy);
    tft.print("Read failed:");
    tft.setCursor(DETAIL_VALUE_X, dy);
    tft.print(err);
    return;
  }

  decode_type_t dt = (decode_type_t)selectedHeader.decodeType;
  tft.setCursor(DETAIL_LABEL_X, dy);
  tft.print("Type:");
  tft.setCursor(DETAIL_VALUE_X, dy);
  tft.print(String(typeToString(dt)));
  tft.setCursor(DETAIL_COL2_LABEL_X, dy);
  tft.print("kHz:");
  tft.setCursor(DETAIL_COL2_VALUE_X, dy);
  tft.printf("%ukHz", (unsigned)selectedHeader.khz);

  tft.setCursor(DETAIL_LABEL_X, dy + DETAIL_LINE_STEP);
  tft.print("Bits:");
  tft.setCursor(DETAIL_VALUE_X, dy + DETAIL_LINE_STEP);
  tft.print((unsigned)selectedHeader.bits);
  tft.setCursor(DETAIL_COL2_LABEL_X, dy + DETAIL_LINE_STEP);
  tft.print("Raw:");
  tft.setCursor(DETAIL_COL2_VALUE_X, dy + DETAIL_LINE_STEP);
  tft.print((unsigned)selectedHeader.rawLen);

  tft.setCursor(DETAIL_LABEL_X, dy + (DETAIL_LINE_STEP * 2));
  tft.print("Val:");
  tft.setCursor(DETAIL_VALUE_X, dy + (DETAIL_LINE_STEP * 2));
  tft.print("0x");
  tft.print(uint64ToString(selectedHeader.value, 16));

  tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
  tft.setCursor(DETAIL_LABEL_X, dy + (DETAIL_LINE_STEP * 3));
  tft.print("SRC:");
  tft.setCursor(DETAIL_VALUE_X, dy + (DETAIL_LINE_STEP * 3));
  tft.print(baseName(selectedPath));

  if (deleteArmed && (int32_t)(millis() - deleteArmUntilMs) < 0) {
    int hintY = dy + (DETAIL_LINE_STEP * 4);
    if (hintY >= profileBottomY() - 12) hintY = profileBottomY() - 12;
    tft.setCursor(DETAIL_LABEL_X, hintY);
    tft.setTextColor(UI_WARN, FEATURE_BG);
    tft.print("Press Delete again to confirm");
  }
}

static void updateSelectionUI(uint16_t oldIndex, bool forceListRedraw = false) {
  if (irTotal == 0) return;
  uint16_t oldPage = pageStartForIndex(oldIndex);
  uint16_t newPage = pageStartForIndex(currentIndex);

  tft.startWrite();
  drawHeaderLine();
  if (forceListRedraw || oldPage != newPage) {
    drawListPage(newPage);
  } else {

    uint16_t pageStart = newPage;
    uint8_t oldRow = (uint8_t)(oldIndex - pageStart);
    uint8_t newRow = (uint8_t)(currentIndex - pageStart);
    ensurePageCache();
    if (oldRow < ITEMS_PER_PAGE) drawRow(pageStart, oldRow);
    if (newRow < ITEMS_PER_PAGE) drawRow(pageStart, newRow);
  }
  drawDetails();
  tft.endWrite();
}

static void selectNext() {
  if (irTotal == 0) return;
  soundPlay(SoundFx::Move); // Mark 1.33 click
  uint16_t oldIdx = currentIndex;
  currentIndex = (uint16_t)((currentIndex + 1) % irTotal);
  selectedValid = false;
  cacheDirty = true;
  deleteArmed = false;
  updateSelectionUI(oldIdx, false);
}

static void selectPrev() {
  if (irTotal == 0) return;
  soundPlay(SoundFx::Move); // Mark 1.33 click
  uint16_t oldIdx = currentIndex;
  currentIndex = (uint16_t)((currentIndex + irTotal - 1) % irTotal);
  selectedValid = false;
  cacheDirty = true;
  deleteArmed = false;
  updateSelectionUI(oldIdx, false);
}

static void handleTouchNavButtons() {
  if (!featureHasTouchNavBar()) {
    return;
  }

  if (isTouchNavButtonPressedEdge(BTN_LEFT)) {
    if (irTotal > 0) deleteProfile(currentIndex);
  }
  if (isTouchNavButtonPressedEdge(BTN_DOWN)) {
    selectNext();
  }
  if (isTouchNavButtonPressedEdge(BTN_UP)) {
    selectPrev();
  }
  if (isTouchNavButtonPressedEdge(BTN_RIGHT)) {
    if (irTotal > 0) transmitProfile(currentIndex);
  }
}

static void updateDisplay() {
  irClearBody(FEATURE_BG);
  float v = readBatteryVoltage();
  drawStatusBar(v, true);
  uiDrawn = false;

  drawHeaderLine();
  if (irTotal == 0) {
    tft.setCursor(LIST_X, HEADER_Y + DETAIL_LINE_H);
    tft.setTextColor(UI_TEXT, FEATURE_BG);
    tft.print(sdLastErr.length() ? sdLastErr : "No profiles on SD.");
    return;
  }
  drawListPage(pageStartForIndex(currentIndex));
  drawDetails();
}

static void transmitProfile(uint16_t idx) {
  if (irTotal == 0 || idx >= irTotal) return;

  String path = irFiles[idx];
  String err;
  IrCaptureHeader h{};
  if (!readHeader(path, h, &err)) {
    showNotification("IR", "Read failed");
    selectedValid = false;
    cacheDirty = true;
    updateDisplay();
    return;
  }
  if (!readRaw(path, h, txRaw, &err)) {
    showNotification("IR", "Raw read failed");
    updateDisplay();
    return;
  }

  irsend.begin();
  irClearContentFrom(40, FEATURE_BG);
  tft.setCursor(10, 44);
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  tft.print("Sending...");

  soundPlay(SoundFx::IrSend); irsend.sendRaw(txRaw, h.rawLen, h.khz);  // Mark 1.27
  delay(250);

  irClearContentFrom(40, FEATURE_BG);
  tft.setCursor(10, 44);
  tft.print("Done!");
  delay(300);

  updateDisplay();
}

static void deleteProfile(uint16_t idx) {
  if (irTotal == 0 || idx >= irTotal) return;

  uint32_t now = millis();
  if (!deleteArmed || (int32_t)(now - deleteArmUntilMs) >= 0) {
    soundPlay(SoundFx::Error); // Mark 1.33 arm-delete warning click
    deleteArmed = true;
    deleteArmUntilMs = now + 3000;
    drawDetails();
    return;
  }

  deleteArmed = false;

  String path = irFiles[idx];
  if (!SD.remove(path)) {
    irClearContentFrom(40, FEATURE_BG);
    tft.setCursor(10, 30 + yshift);
    tft.setTextColor(UI_WARN, FEATURE_BG);
    tft.print("Delete FAILED");
    tft.setCursor(10, 45 + yshift);
    tft.setTextColor(UI_TEXT, FEATURE_BG);
    tft.print(baseName(path));
    delay(1200);
    updateDisplay();
    return;
  }

  refreshSdIndex(false);
  if (irTotal == 0) currentIndex = 0;
  else if (currentIndex >= irTotal) currentIndex = (uint16_t)(irTotal - 1);
  selectedValid = false;
  cacheDirty = true;
  updateDisplay();
}

static void runUI() {

  static const int ICON_NUM = 4;
  static int iconX[ICON_NUM] = {130, 170, 210, 10};
  static int iconY = 20;

  static const unsigned char* icons[ICON_NUM] = {
    bitmap_icon_antenna,
    bitmap_icon_recycle,
    bitmap_icon_undo,
    bitmap_icon_go_back
  };

  if (!uiDrawn) {

    tft.fillRect(0, 20, 240, 16, UI_FG);
    tft.drawLine(0, 20, 240, 20, UI_LINE);
    for (int i = 0; i < ICON_NUM; i++) {
      if (icons[i]) tft.drawBitmap(iconX[i], iconY, icons[i], 16, 16, UI_ICON);
    }
    tft.drawLine(0, 20 + 16, 240, 20 + 16, UI_LINE);
    uiDrawn = true;
  }

  static unsigned long lastAnimationTime = 0;
  static int animationState = 0;
  static int activeIcon = -1;

  if (animationState > 0 && millis() - lastAnimationTime >= 150) {
    if (animationState == 1) {
      tft.drawBitmap(iconX[activeIcon], iconY, icons[activeIcon], 16, 16, UI_ICON);
      animationState = 2;

      switch (activeIcon) {
        case 0:
          if (irTotal > 0) transmitProfile(currentIndex);
          break;
        case 1:
          if (irTotal > 0) deleteProfile(currentIndex);
          break;
        case 2:
          soundPlay(SoundFx::Select); // Mark 1.33 click
          refreshSdIndex(true);
          selectedValid = false;
          cacheDirty = true;
          deleteArmed = false;
          updateDisplay();
          break;
        case 3:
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
    if (feature_active && readTouchXY(x, y)) {

      if (y >= LIST_Y && y < (LIST_Y + (ITEMS_PER_PAGE * ROW_H)) && x >= LIST_X && x < (LIST_X + LIST_W)) {
        uint8_t row = (uint8_t)((y - LIST_Y) / ROW_H);
        uint16_t oldIdx = currentIndex;
        uint16_t start = pageStartForIndex(currentIndex);
        uint16_t idx = (uint16_t)(start + row);
        if (idx < irTotal) {
          currentIndex = idx;
          selectedValid = false;
          cacheDirty = true;
          deleteArmed = false;
          updateSelectionUI(oldIdx, false);
        }
      }

      if (y > 20 && y < (20 + 16)) {
        for (int i = 0; i < ICON_NUM; i++) {
          if (x > iconX[i] && x < iconX[i] + 16) {
            if (icons[i] && animationState == 0) {
              if (i == 3) {
                feature_exit_requested = true;
              } else {
                tft.drawBitmap(iconX[i], iconY, icons[i], 16, 16, FEATURE_BG);
                animationState = 1;
                activeIcon = i;
                lastAnimationTime = millis();
              }
            }
            break;
          }
        }
      }
    }
    lastTouchCheck = millis();
  }
}

void setup() {
  pauseBackgroundRadioTasks(); // Mark 1.33 like SubGHz: GPIO8/9 contention
  setTouchButtonInputEnabled(true);
  irSetSavedNavLabels();
  irsend.begin();
  irClearBody(FEATURE_BG);
  float v = readBatteryVoltage();
  drawStatusBar(v, true);
  uiDrawn = false;

  refreshSdIndex(false);
  cacheDirty = true;
  deleteArmed = false;
  updateDisplay();
  irRedrawNavChrome();
}

void exit() {
  // Mark 1.22: restore shared HAT pins after IR TX use.
#if defined(BOARD_NM_CYD_C5)
  pinMode(IR_TX_PIN, INPUT);           // GPIO8
  pinMode(IR_RX_PIN, OUTPUT);          // GPIO9 = CS
  digitalWrite(IR_RX_PIN, HIGH);
#endif
}

void loop() {
  if (feature_active && (feature_exit_requested || featureExitButtonPressed())) {
    feature_exit_requested = true;
    return;
  }

  maintainTouchNavBar();
  runUI();
  if (uiDrawn) {
    tft.drawFastHLine(0, 20, 240, UI_LINE);
    tft.drawFastHLine(0, 36, 240, UI_LINE);
  }
  handleTouchNavButtons();

  static unsigned long lastDebounceTime = 0;
  const unsigned long debounceDelay = 200;
  static bool prevUp = false;
  static bool prevDown = false;
  static bool prevRight = false;
  static bool prevLeft = false;

  bool prevPressed    = isPhysicalButtonPressed(BTN_UP);
  bool nextPressed    = isPhysicalButtonPressed(BTN_DOWN);
  bool txPressed      = isPhysicalButtonPressed(BTN_RIGHT);
  bool deletePressed  = isPhysicalButtonPressed(BTN_LEFT);

  if (irTotal > 0) {

    if (nextPressed && !prevDown && millis() - lastDebounceTime > debounceDelay) {
      selectNext();
      lastDebounceTime = millis();
    }

    if (prevPressed && !prevUp && millis() - lastDebounceTime > debounceDelay) {
      selectPrev();
      lastDebounceTime = millis();
    }

    if (txPressed && !prevRight && millis() - lastDebounceTime > debounceDelay) {
      transmitProfile(currentIndex);
      lastDebounceTime = millis();
    }

    if (deletePressed && !prevLeft && millis() - lastDebounceTime > debounceDelay) {
      deleteProfile(currentIndex);
      lastDebounceTime = millis();
    }
  } else {
    tft.setCursor(10, 50 + yshift);
    tft.setTextColor(UI_TEXT, FEATURE_BG);
    tft.print(sdLastErr.length() ? sdLastErr : "No profiles on SD.");
  }

  prevUp = prevPressed;
  prevDown = nextPressed;
  prevRight = txPressed;
  prevLeft = deletePressed;
}

}

namespace IRUniversalController {

static constexpr const char* PROFILES_PATH = "/ir_profiles.json";
static constexpr const char* PROFILES_DIR  = "/ir_profiles";

static IRsend s_send(IR_TX_PIN);

static constexpr uint16_t kMaxProfiles = 500;

static constexpr int16_t kToolbarY = 20;
static constexpr int16_t kToolbarH = 16;
static constexpr int16_t kIconSize = 16;
static constexpr int kToolbarBottom = kToolbarY + kToolbarH;
static constexpr int kBodyTop = kToolbarBottom + 1;

static constexpr int kPadX = 10;
static constexpr int kListW = 220;
static constexpr int kDetailLineH = 14;
static constexpr int kDetailLineGap = 3;
static constexpr int kDetailLineStep = kDetailLineH + kDetailLineGap;
static constexpr int kDetailValueX = 50;
static constexpr int kDetailCol2LabelX = 138;
static constexpr int kDetailCol2ValueX = 173;

static constexpr int kInfoBoxX = 4;
static constexpr int kInfoBoxW = 232;
static constexpr int kInfoBoxRight = kInfoBoxX + kInfoBoxW;
static constexpr int kInfoBoxHeaderH = 15;
static constexpr int kInfoLines = 3;
static constexpr int kInfoContentH = kDetailLineStep * (kInfoLines - 1) + kDetailLineH;
static constexpr int kInfoBoxY = kBodyTop + 6;
static constexpr int kInfoBoxH = kInfoBoxHeaderH + kInfoContentH + 8;
static constexpr int kInfoTextY = kInfoBoxY + kInfoBoxHeaderH + 2;
static constexpr int kRemoteKeysTop = kInfoBoxY + kInfoBoxH + 10;

static constexpr int kBrowseHeaderY = kToolbarBottom + 8;
static constexpr int kBrowseHeaderH = 14;
static constexpr int kListY = kBrowseHeaderY + kBrowseHeaderH + 2;

static constexpr int kIconBackX = 10;
static constexpr int kIconBrowseX = 170;
static constexpr int kIconReloadX = 210;

enum KeyId : uint8_t {
  Power = 0,
  Mute,
  VolUp,
  VolDn,
  ChUp,
  ChDn,
  Up,
  Down,
  Left,
  Right,
  Ok,
  Back,
  KeyCount
};

static const char* keyLabel(KeyId k) {
  switch (k) {
    case Power: return "PWR";
    case Mute:  return "MUTE";
    case VolUp: return "VOL+";
    case VolDn: return "VOL-";
    case ChUp:  return "CH+";
    case ChDn:  return "CH-";
    case Up:    return "UP";
    case Down:  return "DOWN";
    case Left:  return "LEFT";
    case Right: return "RIGHT";
    case Ok:    return "OK";
    case Back:  return "BACK";
    default:    return "?";
  }
}

struct Profile {
  String name;
  String category;
  String brand;
  decode_type_t proto = decode_type_t::UNKNOWN;
  uint16_t bits = 0;
  // Keep as 64-bit so we can support protocols like RC6 (36-bit), Panasonic (48-bit),
  // Pioneer (64-bit), etc. Avoid ArduinoJson's 64-bit requirement by only parsing
  // 64-bit values from strings (not Variant::as<uint64_t>).
  uint64_t code[KeyCount]{};
  bool has[KeyCount]{};
};

static std::vector<Profile> s_profiles;
static int s_profileIdx = 0;
static bool s_uiDrawn = false;
static String s_lastErr = "";
static bool s_loadedFromSd = false;

static FeatureUI::Button s_keyBtns[KeyCount];

// Browser state.
enum class Screen : uint8_t { Remote, Category, Brand, Profile };
static Screen s_screen = Screen::Remote;
static std::vector<String> s_categories;
static std::vector<String> s_brands;
static std::vector<int> s_filteredProfileIdx;   
static String s_selectedCategory = "";
static String s_selectedBrand = "";
static int s_listSel = 0;
static uint32_t s_browseVersion = 0;

static const unsigned char* keyIcon(KeyId k) {
  switch (k) {
    case Power: return bitmap_icon_power;
    case Mute:  return bitmap_icon_dialog;
    case VolUp: return bitmap_icon_sort_up_plus;
    case VolDn: return bitmap_icon_sort_down_minus;
    case ChUp:  return bitmap_icon_UP;
    case ChDn:  return bitmap_icon_DOWN;
    case Up:    return bitmap_icon_UP;
    case Down:  return bitmap_icon_DOWN;
    case Left:  return bitmap_icon_LEFT;
    case Right: return bitmap_icon_RIGHT;
    case Ok:    return bitmap_icon_start;
    case Back:  return bitmap_icon_go_back;
    default:    return nullptr;
  }
}

static void drawKeyButton(KeyId k, bool pressed = false) {
  const FeatureUI::Button& b = s_keyBtns[(int)k];
  if (b.w <= 0 || b.h <= 0) return;

  const bool disabled = b.disabled;
  const uint16_t fill = disabled ? UI_BG : (pressed ? UI_FG : UI_BG);
  const uint16_t edge = disabled ? UI_LINE : (pressed ? UI_ICON : UI_LINE);

  tft.fillRoundRect(b.x, b.y, b.w, b.h, 6, fill);
  tft.drawRoundRect(b.x, b.y, b.w, b.h, 6, edge);

  const unsigned char* ico = keyIcon(k);
  if (ico) {
    const int iconSize = 16;
    const int ix = b.x + (b.w - iconSize) / 2;
    const int iy = b.y + (b.h - iconSize) / 2;
    tft.drawBitmap(ix, iy, ico, iconSize, iconSize, disabled ? UI_DIM_TEXT : UI_ICON);
  }
}

static String shortStatusLine(const String& s, int maxLen = 32) {
  if ((int)s.length() <= maxLen) return s;
  return s.substring(0, maxLen);
}

static String truncateWithEllipsis(const String& s, int maxPx) {
  if (maxPx <= 0 || s.length() == 0) return s;
  if ((int)tft.textWidth(s, 1) <= maxPx) return s;
  const int ellW = tft.textWidth("...", 1);
  String out = s;
  while (out.length() > 0 && (int)tft.textWidth(out, 1) + ellW > maxPx) {
    out.remove(out.length() - 1);
  }
  return out + "...";
}

static String normalizeToken(const String& in) {
  String s;
  s.reserve(in.length());
  for (int i = 0; i < (int)in.length(); i++) {
    char c = in[i];
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) s += c;
  }
  return s;
}

static bool keyFromToken(const String& tok, KeyId& out) {
  String k = normalizeToken(tok);
  if (k == "POWER" || k == "PWR") { out = Power; return true; }
  if (k == "MUTE") { out = Mute; return true; }
  if (k == "VOLUP" || k == "VOLUMEUP" || k == "VOLPLUS" || k == "VUP" || k == "VOLP") { out = VolUp; return true; }
  if (k == "VOLDN" || k == "VOLDOWN" || k == "VOLUMEDOWN" || k == "VOLMINUS" || k == "VDN" || k == "VOLM") { out = VolDn; return true; }
  if (k == "CHUP" || k == "CHANUP" || k == "CHANNELUP" || k == "CHPLUS") { out = ChUp; return true; }
  if (k == "CHDN" || k == "CHDOWN" || k == "CHANDOWN" || k == "CHANNELDOWN" || k == "CHMINUS") { out = ChDn; return true; }
  if (k == "UP") { out = Up; return true; }
  if (k == "DOWN" || k == "DN") { out = Down; return true; }
  if (k == "LEFT") { out = Left; return true; }
  if (k == "RIGHT") { out = Right; return true; }
  if (k == "OK" || k == "ENTER" || k == "SELECT") { out = Ok; return true; }
  if (k == "BACK" || k == "RETURN" || k == "EXIT") { out = Back; return true; }
  return false;
}

static bool protoFromToken(const String& tok, decode_type_t& out) {
  String p = normalizeToken(tok);
  if (p == "NEC") { out = decode_type_t::NEC; return true; }
  if (p == "NECLIKE") { out = decode_type_t::NEC_LIKE; return true; }
  if (p == "SONY" || p == "SIRC") { out = decode_type_t::SONY; return true; }
  if (p == "SAMSUNG" || p == "SAMSUNG32" || p == "SAMSUNG36") { out = decode_type_t::SAMSUNG36; return true; }
  if (p == "LG") { out = decode_type_t::LG; return true; }
  if (p == "LG2") { out = decode_type_t::LG2; return true; }
  if (p == "JVC") { out = decode_type_t::JVC; return true; }
  if (p == "DENON") { out = decode_type_t::DENON; return true; }
  if (p == "PANASONIC" || p == "KASEIKYO") { out = decode_type_t::PANASONIC; return true; }
  if (p == "RC5" || p == "RC5X") { out = decode_type_t::RC5; return true; }
  if (p == "RC6") { out = decode_type_t::RC6; return true; }
  if (p == "PIONEER") { out = decode_type_t::PIONEER; return true; }
  if (p == "DISH") { out = decode_type_t::DISH; return true; }
  if (p == "GICABLE") { out = decode_type_t::GICABLE; return true; }
  if (p == "EPSON") { out = decode_type_t::EPSON; return true; }

  return false;
}

static String inferCategoryFromName(const String& name) {
  String n = name;
  n.toUpperCase();
  if (n.indexOf("TV") >= 0) return "TV";
  if (n.indexOf("AVR") >= 0 || n.indexOf("RECEIVER") >= 0 || n.indexOf("SOUNDBAR") >= 0) return "AVR";
  if (n.indexOf("PROJECTOR") >= 0) return "PROJECTOR";
  if (n.indexOf("XBOX") >= 0 || n.indexOf("PLAYSTATION") >= 0) return "GAME";
  if (n.indexOf("AC") >= 0 || n.indexOf("AIR") >= 0) return "AC";
  if (n.indexOf("CABLE") >= 0 || n.indexOf("DISH") >= 0 || n.indexOf("STB") >= 0) return "STB";
  return "OTHER";
}

static String inferBrandFromName(const String& name) {
  int par = name.indexOf('(');
  String s = (par > 0) ? name.substring(0, par) : name;
  s.trim();
  int sp = s.indexOf(' ');
  if (sp > 0) s = s.substring(0, sp);
  s.trim();
  if (!s.length()) return "UNKNOWN";
  s.toUpperCase();
  return s;
}

static void loadBuiltinProfiles() {
  s_profiles.clear();

  {
    Profile p{};
    p.name = "Samsung TV (common)";
    p.proto = decode_type_t::SAMSUNG36;
    p.bits = 32;
    p.code[Power] = 0xE0E040BFu; p.has[Power] = true;
    p.code[Mute]  = 0xE0E0F00Fu; p.has[Mute]  = true;
    p.code[VolUp] = 0xE0E0E01Fu; p.has[VolUp] = true;
    p.code[VolDn] = 0xE0E0D02Fu; p.has[VolDn] = true;
    p.code[ChUp]  = 0xE0E048B7u; p.has[ChUp]  = true;
    p.code[ChDn]  = 0xE0E008F7u; p.has[ChDn]  = true;
    p.code[Up]    = 0xE0E006F9u; p.has[Up]    = true;
    p.code[Down]  = 0xE0E08679u; p.has[Down]  = true;
    p.code[Left]  = 0xE0E0A659u; p.has[Left]  = true;
    p.code[Right] = 0xE0E046B9u; p.has[Right] = true;
    p.code[Ok]    = 0xE0E016E9u; p.has[Ok]    = true;
    p.code[Back]  = 0xE0E01AE5u; p.has[Back]  = true;
    s_profiles.push_back(p);
  }

  {
    Profile p{};
    p.name = "LG TV (common)";
    p.proto = decode_type_t::NEC;
    p.bits = 32;
    p.code[Power] = 0x20DF10EFu; p.has[Power] = true;
    p.code[Mute]  = 0x20DF906Fu; p.has[Mute]  = true;
    p.code[VolUp] = 0x20DF40BFu; p.has[VolUp] = true;
    p.code[VolDn] = 0x20DFC03Fu; p.has[VolDn] = true;
    p.code[ChUp]  = 0x20DF00FFu; p.has[ChUp]  = true;
    p.code[ChDn]  = 0x20DF807Fu; p.has[ChDn]  = true;
    p.code[Up]    = 0x20DF02FDu; p.has[Up]    = true;
    p.code[Down]  = 0x20DF827Du; p.has[Down]  = true;
    p.code[Left]  = 0x20DFE01Fu; p.has[Left]  = true;
    p.code[Right] = 0x20DF609Fu; p.has[Right] = true;
    p.code[Ok]    = 0x20DF22DDu; p.has[Ok]    = true;
    p.code[Back]  = 0x20DF14EBu; p.has[Back]  = true;
    s_profiles.push_back(p);
  }

  {
    Profile p{};
    p.name = "Sony TV (common)";
    p.proto = decode_type_t::SONY;
    p.bits = 12;
    p.code[Power] = 0x0A90u; p.has[Power] = true;
    p.code[Mute]  = 0x0290u; p.has[Mute]  = true;
    p.code[VolUp] = 0x0490u; p.has[VolUp] = true;
    p.code[VolDn] = 0x0C90u; p.has[VolDn] = true;
    p.code[ChUp]  = 0x0090u; p.has[ChUp]  = true;
    p.code[ChDn]  = 0x0890u; p.has[ChDn]  = true;
    s_profiles.push_back(p);
  }

  {
    Profile p{};
    p.name = "Xbox 360";
    p.proto = decode_type_t::RC6;
    p.bits = 36;
    p.code[Power] = 0x0C800F740Cu; p.has[Power] = true;  
    s_profiles.push_back(p);
  }

  {
    Profile p{};
    p.name = "Epson Projector";
    p.proto = decode_type_t::EPSON;
    p.bits = 32;
    p.code[Power] = 0xC1AA09F6u; p.has[Power] = true;
    s_profiles.push_back(p);
  }

  {
    Profile p{};
    p.name = "JVC VCR";
    p.proto = decode_type_t::JVC;
    p.bits = 16;
    p.code[Power] = 0xC2B8u; p.has[Power] = true; 
    s_profiles.push_back(p);
  }

  {
    Profile p{};
    p.name = "Denon AVR";
    p.proto = decode_type_t::DENON;
    p.bits = 15;
    p.code[Power] = 0x2278u; p.has[Power] = true;
    s_profiles.push_back(p);
  }

  {
    Profile p{};
    p.name = "Denon AVR";
    p.proto = decode_type_t::DENON;
    p.bits = 48;
    p.code[Power] = 0x2A4C028D6CE3ULL; p.has[Power] = true;
    s_profiles.push_back(p);
  }

  {
    Profile p{};
    p.name = "Panasonic";
    p.proto = decode_type_t::PANASONIC;
    p.bits = 48;
    p.code[Power] = 0x40040190ED7CULL; p.has[Power] = true;
    s_profiles.push_back(p);
  }

  {
    Profile p{};
    p.name = "Pioneer";
    p.proto = decode_type_t::PIONEER;
    p.bits = 64;
    p.code[Power] = 0x55FF00AAAA00FF55ULL; p.has[Power] = true;
    s_profiles.push_back(p);
  }

  {
    Profile p{};
    p.name = "DISH";
    p.proto = decode_type_t::DISH;
    p.bits = 16;
    p.code[Power] = 0x9C00u; p.has[Power] = true;
    s_profiles.push_back(p);
  }

  {
    Profile p{};
    p.name = "GI Cable";
    p.proto = decode_type_t::GICABLE;
    p.bits = 16;
    p.code[Power] = 0x8807u; p.has[Power] = true;
    s_profiles.push_back(p);
  }

  s_lastErr = "Built-in profiles";
}

static bool endsWith(const String& s, const char* suf) {
  int sl = s.length();
  int tl = (int)strlen(suf);
  if (tl > sl) return false;
  return s.substring(sl - tl) == suf;
}

static bool parseProfilesJson(File& f, size_t docCapacity, String* errOut = nullptr) {
  // Filter doc: keep only the fields profiles actually use, so
  // unknown/extra JSON does not eat heap (roughly halves the doc
  // for files with extra metadata). Both shapes are covered:
  // {"profiles":[{...}]} and a single profile object.
  StaticJsonDocument<512> filter;
  JsonObject fp = filter["profiles"][0].to<JsonObject>();
  const char* kFields[] = {"name", "protocol", "category", "brand", "bits", "codes"};
  for (const char* k : kFields) {
    fp[k] = true;
    filter[k] = true;
  }

  // Heap cap: ArduinoJson v7 documents grow elastically (the
  // capacity argument is ignored), so the real guard is a
  // file-size pre-check against free heap plus the filter above.
  // A file that cannot fit is rejected honestly, not OOM-parsed.
  const size_t fileSize = (size_t)f.size();
  size_t heapCap = (size_t)ESP.getFreeHeap() / 2;
  if (heapCap > 131072) heapCap = 131072;
  if (heapCap < 2048) heapCap = 2048;
  if (fileSize > heapCap * 2) {
    if (errOut) *errOut = "JSON too large for heap";
    return false;
  }
  size_t capacity = fileSize / 2 + 1024;
  if (capacity < docCapacity) capacity = docCapacity;
  if (capacity > heapCap) capacity = heapCap;
  if (capacity < 512) capacity = 512;

  DynamicJsonDocument doc(capacity);
  DeserializationError err;
  for (;;) {
    err = deserializeJson(doc, f, DeserializationOption::Filter(filter));
    if (!err || err != DeserializationError::NoMemory || capacity >= heapCap) break;
    capacity *= 2;
    if (capacity > heapCap) capacity = heapCap;
    if (!f.seek(0)) break;
    doc.clear(); // retry from a clean doc at the larger capacity
  }
  if (err) {
    if (errOut) {
      *errOut = (err == DeserializationError::NoMemory)
                    ? "JSON too large for heap"
                    : "JSON parse failed";
    }
    return false;
  }

  JsonArray arr = doc["profiles"].as<JsonArray>();
  if (!arr.isNull()) {
    for (JsonVariant v : arr) {
      JsonObject o = v.as<JsonObject>();
      if (o.isNull()) continue;

      const char* nm = o["name"] | "";
      const char* pr = o["protocol"] | "";
      const char* cat = o["category"] | "";
      const char* br  = o["brand"] | "";
      decode_type_t proto = decode_type_t::UNKNOWN;
      if (!protoFromToken(String(pr), proto)) continue;

      Profile p{};
      p.name = String(nm);
      if (!p.name.length()) p.name = String(pr);
      p.category = String(cat);
      p.brand = String(br);
      if (!p.category.length()) p.category = inferCategoryFromName(p.name);
      if (!p.brand.length()) p.brand = inferBrandFromName(p.name);
      p.proto = proto;
      p.bits = (uint16_t)(o["bits"] | ((proto == decode_type_t::SONY) ? 12 : 32));

      JsonObject codes = o["codes"].as<JsonObject>();
      if (!codes.isNull()) {
        for (JsonPair kv : codes) {
          String keyName = String(kv.key().c_str());
          KeyId kid;
          if (!keyFromToken(keyName, kid)) continue;

          const char* valStr = kv.value().as<const char*>();
          uint64_t code = 0;
          bool ok = false;
          if (valStr && strlen(valStr)) {
            String s(valStr);
            s.trim();
            if (s.startsWith("0x") || s.startsWith("0X")) {
              code = strtoull(s.c_str() + 2, nullptr, 16);
              ok = true;
            } else {
              code = strtoull(s.c_str(), nullptr, 10);
              ok = true;
            }
          } else if (kv.value().is<uint32_t>()) {
            code = (uint64_t)kv.value().as<uint32_t>();
            ok = true;
          } else if (kv.value().is<uint16_t>()) {
            code = (uint64_t)kv.value().as<uint16_t>();
            ok = true;
          } else if (kv.value().is<uint8_t>()) {
            code = (uint64_t)kv.value().as<uint8_t>();
            ok = true;
          }
          if (!ok) continue;

          p.code[kid] = code;
          p.has[kid] = true;
        }
      }

      s_profiles.push_back(p);
      if ((int)s_profiles.size() >= (int)kMaxProfiles) break;
    }
    return !s_profiles.empty();
  }

  JsonObject o = doc.as<JsonObject>();
  if (!o.isNull() && (o.containsKey("name") || o.containsKey("protocol"))) {
    const char* nm = o["name"] | "";
    const char* pr = o["protocol"] | "";
    const char* cat = o["category"] | "";
    const char* br  = o["brand"] | "";
    decode_type_t proto = decode_type_t::UNKNOWN;
    if (!protoFromToken(String(pr), proto)) { if (errOut) *errOut = "Bad protocol"; return false; }

    Profile p{};
    p.name = String(nm);
    if (!p.name.length()) p.name = String(pr);
    p.category = String(cat);
    p.brand = String(br);
    if (!p.category.length()) p.category = inferCategoryFromName(p.name);
    if (!p.brand.length()) p.brand = inferBrandFromName(p.name);
    p.proto = proto;
    p.bits = (uint16_t)(o["bits"] | ((proto == decode_type_t::SONY) ? 12 : 32));

    JsonObject codes = o["codes"].as<JsonObject>();
    if (!codes.isNull()) {
      for (JsonPair kv : codes) {
        String keyName = String(kv.key().c_str());
        KeyId kid;
        if (!keyFromToken(keyName, kid)) continue;
        const char* valStr = kv.value().as<const char*>();
        if (!valStr || !strlen(valStr)) continue;
        String s(valStr);
        s.trim();
        uint64_t code = 0;
        if (s.startsWith("0x") || s.startsWith("0X")) code = strtoull(s.c_str() + 2, nullptr, 16);
        else code = strtoull(s.c_str(), nullptr, 10);
        p.code[kid] = code;
        p.has[kid] = true;
      }
    }
    s_profiles.push_back(p);
    return true;
  }

  if (errOut) *errOut = "No profiles";
  return false;
}

static bool loadProfilesFromSd(String* errOut = nullptr) {
  if (!isSDCardAvailable()) { if (errOut) *errOut = "SD not available"; return false; }
  s_profiles.clear();

  if (SD.exists(PROFILES_PATH)) {
    File f = SD.open(PROFILES_PATH, FILE_READ);
    if (!f) { if (errOut) *errOut = "Open /ir_profiles.json failed"; return false; }
    String perr;

    bool ok = parseProfilesJson(f, 8192, &perr);
    f.close();
    if (!ok) { if (errOut) *errOut = perr; return false; }
    if (errOut) *errOut = String("Loaded ") + String((int)s_profiles.size()) + " profiles";
    return true;
  }

  if (!SD.exists(PROFILES_DIR)) { if (errOut) *errOut = "No /ir_profiles.json or /ir_profiles/"; return false; }
  File d = SD.open(PROFILES_DIR);
  if (!d) { if (errOut) *errOut = "Open /ir_profiles failed"; return false; }

  uint16_t loaded = 0;
  for (;;) {
    File f = d.openNextFile();
    if (!f) break;
    if (!f.isDirectory()) {
      String name = String(f.name());
      if (endsWith(name, ".json")) {
        String perr;
        if (parseProfilesJson(f, 2048, &perr)) {
          loaded++;
          if ((int)s_profiles.size() >= (int)kMaxProfiles) { f.close(); break; }
        }
      }
    }
    f.close();
  }
  d.close();

  if (s_profiles.empty()) { if (errOut) *errOut = "No profiles in /ir_profiles/"; return false; }
  if (errOut) *errOut = String("Loaded ") + String((int)s_profiles.size()) + " profiles";
  return true;
}

static void refreshProfiles() {
  s_lastErr = "";
  s_loadedFromSd = false;

  String err;
  if (loadProfilesFromSd(&err)) {
    s_loadedFromSd = true;
    s_lastErr = String("SD: ") + (err.length() ? err : String((int)s_profiles.size()));
  } else {
    loadBuiltinProfiles();
    s_loadedFromSd = false;
    if (err.length()) s_lastErr = "Built-in (SD: " + err + ")";
    else s_lastErr = "Built-in";
  }

  if (s_profileIdx < 0) s_profileIdx = 0;
  if (s_profileIdx >= (int)s_profiles.size()) s_profileIdx = 0;
}

static void browseBack();
static void openCategoryBrowser();
static void reloadUniversalProfiles();

static void drawToolbar() {
  tft.fillRect(0, kToolbarY, 240, kToolbarH, UI_FG);
  tft.drawFastHLine(0, 19, 240, UI_LINE);
  tft.drawBitmap(kIconBackX, kToolbarY, bitmap_icon_go_back, kIconSize, kIconSize, UI_ICON);

  if (s_screen == Screen::Remote) {
    // Mark 1.34: TV-B-Gone moved out to its own IR-menu feature
    // (IRMortalTvBgone below); no TV-B-Gone entry inside Universal.
    tft.drawBitmap(kIconBrowseX, kToolbarY, bitmap_icon_list, kIconSize, kIconSize, UI_ICON);
    tft.drawBitmap(kIconReloadX, kToolbarY, bitmap_icon_undo, kIconSize, kIconSize, UI_ICON);
  }

  tft.drawFastHLine(0, kToolbarBottom, 240, UI_LINE);
}

static void drawInfoPanel() {
  const int panelH = kRemoteKeysTop - kBodyTop;
  tft.fillRect(0, kBodyTop, 240, panelH, FEATURE_BG);

  tft.drawRoundRect(kInfoBoxX, kInfoBoxY, kInfoBoxW, kInfoBoxH, 3, UI_LINE);
  tft.setTextFont(1);
  tft.setTextSize(1);
  tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
  tft.drawString("Profile", kInfoBoxX + 4, kInfoBoxY + 3);

  if (s_profiles.empty()) {
    tft.setTextColor(UI_WARN, FEATURE_BG);
    tft.setCursor(kPadX, kInfoTextY);
    tft.print(shortStatusLine(s_lastErr.length() ? s_lastErr : "No profiles", 32));
    return;
  }

  const Profile& p = s_profiles[s_profileIdx];

  tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
  tft.setCursor(kPadX, kInfoTextY);
  tft.print("Name:");
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  tft.setCursor(kDetailValueX, kInfoTextY);
  const int nameMaxW = kDetailCol2LabelX - kDetailValueX - 4;
  tft.print(truncateWithEllipsis(p.name, nameMaxW));
  tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
  tft.setCursor(kDetailCol2LabelX, kInfoTextY);
  tft.print("Idx:");
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  tft.setCursor(kDetailCol2ValueX, kInfoTextY);
  tft.printf("%d/%d", s_profileIdx + 1, (int)s_profiles.size());

  tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
  tft.setCursor(kPadX, kInfoTextY + kDetailLineStep);
  tft.print("Type:");
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  tft.setCursor(kDetailValueX, kInfoTextY + kDetailLineStep);
  const int typeMaxW = kDetailCol2LabelX - kDetailValueX - 4;
  tft.print(truncateWithEllipsis(String(typeToString(p.proto)), typeMaxW));
  tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
  tft.setCursor(kDetailCol2LabelX, kInfoTextY + kDetailLineStep);
  tft.print("Bits:");
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  tft.setCursor(kDetailCol2ValueX, kInfoTextY + kDetailLineStep);
  tft.print((unsigned)p.bits);

  tft.setTextColor(UI_DIM_TEXT, FEATURE_BG);
  tft.setCursor(kPadX, kInfoTextY + (kDetailLineStep * 2));
  tft.print("Src:");
  tft.setTextColor(s_loadedFromSd ? UI_OK : UI_DIM_TEXT, FEATURE_BG);
  tft.setCursor(kDetailValueX, kInfoTextY + (kDetailLineStep * 2));
  tft.print(s_loadedFromSd ? "SD card" : "Built-in");
}

static void drawBrowseHeader() {
  tft.fillRect(0, kBodyTop, 240, kListY - kBodyTop, FEATURE_BG);
  tft.setTextFont(1);
  tft.setTextSize(1);
  tft.setTextColor(UI_ICON, FEATURE_BG);
  tft.setCursor(kPadX, kBrowseHeaderY);
  if (s_screen == Screen::Category) {
    tft.print("Select Category");
  } else if (s_screen == Screen::Brand) {
    tft.print("Brand:");
    tft.setTextColor(UI_TEXT, FEATURE_BG);
    tft.setCursor(kDetailValueX, kBrowseHeaderY);
    String cat = s_selectedCategory.length() ? s_selectedCategory : "ALL";
    if (cat.length() > 18) cat = cat.substring(0, 18);
    tft.print(cat);
  } else if (s_screen == Screen::Profile) {
    tft.print("Profile:");
    tft.setTextColor(UI_TEXT, FEATURE_BG);
    tft.setCursor(kDetailValueX, kBrowseHeaderY);
    String br = s_selectedBrand.length() ? s_selectedBrand : "ALL";
    if (br.length() > 18) br = br.substring(0, 18);
    tft.print(br);
  }
  tft.drawFastHLine(kPadX, kListY - 1, kListW, UI_LINE);
}

static bool handleToolbarTouch(int x, int y) {
  if (y <= kToolbarY || y >= kToolbarBottom) return false;

  if (x > kIconBackX && x < (kIconBackX + kIconSize)) {
    if (s_screen == Screen::Remote) {
      feature_exit_requested = true;
    } else {
      browseBack();
      s_uiDrawn = false;
    }
    return true;
  }

  if (s_screen != Screen::Remote) return false;

  if (x > kIconBrowseX && x < (kIconBrowseX + kIconSize)) {
    openCategoryBrowser();
    return true;
  }
  if (x > kIconReloadX && x < (kIconReloadX + kIconSize)) {
    reloadUniversalProfiles();
    return true;
  }
  return false;
}

static void rebuildCategoriesAndBrands() {
  s_categories.clear();
  s_brands.clear();
  if (s_profiles.empty()) return;

  auto addUnique = [](std::vector<String>& v, const String& s) {
    for (auto& x : v) if (x == s) return;
    v.push_back(s);
  };

  for (auto& p : s_profiles) {
    addUnique(s_categories, p.category.length() ? p.category : String("OTHER"));
  }
  std::sort(s_categories.begin(), s_categories.end());
  s_browseVersion++;
}

static void rebuildBrandsForCategory(const String& cat) {
  s_brands.clear();
  if (s_profiles.empty()) return;
  auto addUnique = [](std::vector<String>& v, const String& s) {
    for (auto& x : v) if (x == s) return;
    v.push_back(s);
  };
  addUnique(s_brands, "ALL");
  for (auto& p : s_profiles) {
    if (p.category == cat) addUnique(s_brands, p.brand.length() ? p.brand : String("UNKNOWN"));
  }
  std::sort(s_brands.begin() + 1, s_brands.end());
  s_browseVersion++;
}

static void rebuildFilteredProfiles() {
  s_filteredProfileIdx.clear();
  if (s_profiles.empty()) return;

  for (int i = 0; i < (int)s_profiles.size(); i++) {
    const Profile& p = s_profiles[i];
    if (s_selectedCategory.length() && p.category != s_selectedCategory) continue;
    if (s_selectedBrand.length() && s_selectedBrand != "ALL" && p.brand != s_selectedBrand) continue;
    s_filteredProfileIdx.push_back(i);
  }
  s_browseVersion++;
}

static constexpr int LIST_ROW_H = 18;

static int listTopY() { return kListY; }
static int universalContentBottom() { return irContentBottom(); }
static int listRowsVisible() {
  int h = universalContentBottom() - listTopY() - 4;
  int rows = h / LIST_ROW_H;
  if (rows < 4) rows = 4;
  if (rows > 10) rows = 10;
  return rows;
}

static void drawListRow(int y, const String& left, const String& right, bool selected) {
  uint16_t bg = selected ? UI_FG : FEATURE_BG;
  uint16_t fg = selected ? UI_ICON : UI_TEXT;
  tft.fillRect(kPadX, y, kListW, LIST_ROW_H - 1, bg);
  tft.setTextFont(1);
  tft.setTextColor(fg, bg);
  tft.setCursor(kPadX, y + 4);
  tft.print(truncateWithEllipsis(left, kListW - 4));
  if (right.length()) {
    int tw = tft.textWidth(right, 1);
    tft.setCursor(kPadX + kListW - tw, y + 4);
    tft.print(right);
  }
}

static void drawListScreen(const std::vector<String>& items) {
  static Screen s_lastListScreen = Screen::Remote;
  static int s_lastSel = -1;
  static int s_lastPageStart = -1;
  static uint32_t s_lastBrowseVersion = 0;

  const int top = listTopY();
  const int rows = listRowsVisible();
  const int total = (int)items.size();
  if (s_listSel < 0) s_listSel = 0;
  if (total > 0 && s_listSel >= total) s_listSel = total - 1;

  int pageStart = (rows > 0) ? ((s_listSel / rows) * rows) : 0;
  const bool needFull =
      (s_lastListScreen != s_screen) ||
      (s_lastBrowseVersion != s_browseVersion) ||
      (s_lastPageStart != pageStart) ||
      (s_lastSel < 0);

  if (needFull) {
    tft.fillRect(0, listTopY(), 240, universalContentBottom() - listTopY(), FEATURE_BG);
    for (int r = 0; r < rows; r++) {
      int idx = pageStart + r;
      if (idx >= total) break;
      drawListRow(top + r * LIST_ROW_H, items[idx], "", idx == s_listSel);
    }
  } else {
    int oldSel = s_lastSel;
    int newSel = s_listSel;
    int oldRow = oldSel - pageStart;
    int newRow = newSel - pageStart;
    if (oldRow >= 0 && oldRow < rows && oldSel >= 0 && oldSel < total) {
      drawListRow(top + oldRow * LIST_ROW_H, items[oldSel], "", false);
    }
    if (newRow >= 0 && newRow < rows && newSel >= 0 && newSel < total) {
      drawListRow(top + newRow * LIST_ROW_H, items[newSel], "", true);
    }
  }

  s_lastListScreen = s_screen;
  s_lastSel = s_listSel;
  s_lastPageStart = pageStart;
  s_lastBrowseVersion = s_browseVersion;
}

static int browseItemCount() {
  if (s_screen == Screen::Category) return (int)s_categories.size();
  if (s_screen == Screen::Brand) return (int)s_brands.size();
  if (s_screen == Screen::Profile) return (int)s_filteredProfileIdx.size();
  return 0;
}

static std::vector<String> profileBrowseNames() {
  std::vector<String> names;
  names.reserve(s_filteredProfileIdx.size());
  for (int idx : s_filteredProfileIdx) {
    if (idx < 0 || idx >= (int)s_profiles.size()) continue;
    names.push_back(s_profiles[idx].name);
  }
  return names;
}

static void redrawBrowseListOnly() {
  if (s_screen == Screen::Category) drawListScreen(s_categories);
  else if (s_screen == Screen::Brand) drawListScreen(s_brands);
  else if (s_screen == Screen::Profile) drawListScreen(profileBrowseNames());
}

static void bumpBrowseSelection(int delta) {
  const int total = browseItemCount();
  if (total <= 0) return;
  soundPlay(SoundFx::Move); // Mark 1.33 click
  s_listSel += delta;
  if (s_listSel < 0) s_listSel = 0;
  if (s_listSel >= total) s_listSel = total - 1;
  redrawBrowseListOnly();
}

static void layoutKeyButtons() {
  const int topY = kRemoteKeysTop;
  const int bottomY = universalContentBottom() - 6;

  const int gap = 6;
  const int topBtnH = 34;
  const int topBtnW = (kInfoBoxW - 2 * gap) / 3;
  const int yTop = topY;
  const int x0 = kInfoBoxX;
  const int x1 = x0 + topBtnW + gap;
  const int x2 = kInfoBoxRight - topBtnW;
  s_keyBtns[(int)Power] = {(int16_t)x0,(int16_t)yTop,(int16_t)topBtnW,(int16_t)topBtnH,keyLabel(Power),FeatureUI::ButtonStyle::Secondary,true};
  s_keyBtns[(int)Mute]  = {(int16_t)x1,(int16_t)yTop,(int16_t)topBtnW,(int16_t)topBtnH,keyLabel(Mute), FeatureUI::ButtonStyle::Secondary,true};
  s_keyBtns[(int)Back]  = {(int16_t)x2,(int16_t)yTop,(int16_t)topBtnW,(int16_t)topBtnH,keyLabel(Back), FeatureUI::ButtonStyle::Secondary,true};

  const int yMidTop = yTop + topBtnH + 8;
  const int midH = bottomY - yMidTop;
  const int rockerW = 54;
  const int rockerH = 72;
  const int dpadSize = 92;
  const int dpadX = (240 - dpadSize) / 2;
  const int dpadY = yMidTop + (midH - dpadSize) / 2;

  const int volX = kInfoBoxX;
  const int chX = kInfoBoxRight - rockerW;
  const int rockerY = yMidTop + (midH - rockerH) / 2;
  s_keyBtns[(int)VolUp] = {(int16_t)volX,(int16_t)rockerY,(int16_t)rockerW,(int16_t)(rockerH/2 - 2),keyLabel(VolUp),FeatureUI::ButtonStyle::Secondary,true};
  s_keyBtns[(int)VolDn] = {(int16_t)volX,(int16_t)(rockerY + rockerH/2 + 2),(int16_t)rockerW,(int16_t)(rockerH/2 - 2),keyLabel(VolDn),FeatureUI::ButtonStyle::Secondary,true};
  s_keyBtns[(int)ChUp]  = {(int16_t)chX,(int16_t)rockerY,(int16_t)rockerW,(int16_t)(rockerH/2 - 2),keyLabel(ChUp),FeatureUI::ButtonStyle::Secondary,true};
  s_keyBtns[(int)ChDn]  = {(int16_t)chX,(int16_t)(rockerY + rockerH/2 + 2),(int16_t)rockerW,(int16_t)(rockerH/2 - 2),keyLabel(ChDn),FeatureUI::ButtonStyle::Secondary,true};

  const int unit = 28;
  const int okSize = 38;
  const int okX = dpadX + (dpadSize - okSize) / 2;
  const int okY = dpadY + (dpadSize - okSize) / 2;
  s_keyBtns[(int)Ok]    = {(int16_t)okX,(int16_t)okY,(int16_t)okSize,(int16_t)okSize,keyLabel(Ok),FeatureUI::ButtonStyle::Secondary,true};
  s_keyBtns[(int)Up]    = {(int16_t)(dpadX + (dpadSize - unit)/2),(int16_t)dpadY,(int16_t)unit,(int16_t)unit,keyLabel(Up),FeatureUI::ButtonStyle::Secondary,true};
  s_keyBtns[(int)Down]  = {(int16_t)(dpadX + (dpadSize - unit)/2),(int16_t)(dpadY + dpadSize - unit),(int16_t)unit,(int16_t)unit,keyLabel(Down),FeatureUI::ButtonStyle::Secondary,true};
  s_keyBtns[(int)Left]  = {(int16_t)dpadX,(int16_t)(dpadY + (dpadSize - unit)/2),(int16_t)unit,(int16_t)unit,keyLabel(Left),FeatureUI::ButtonStyle::Secondary,true};
  s_keyBtns[(int)Right] = {(int16_t)(dpadX + dpadSize - unit),(int16_t)(dpadY + (dpadSize - unit)/2),(int16_t)unit,(int16_t)unit,keyLabel(Right),FeatureUI::ButtonStyle::Secondary,true};
}

static void drawKeys() {
  layoutKeyButtons();
  tft.fillRect(0, kRemoteKeysTop, 240, universalContentBottom() - kRemoteKeysTop, FEATURE_BG);

  if (s_profiles.empty()) {
    tft.setTextFont(1);
    tft.setTextColor(UI_TEXT, FEATURE_BG);
    tft.setCursor(kPadX, kRemoteKeysTop + 12);
    tft.print("Add SD profiles:");
    tft.setCursor(kPadX, kRemoteKeysTop + 26);
    tft.print("/ir_profiles.json");
    tft.setCursor(kPadX, kRemoteKeysTop + 40);
    tft.print("or /ir_profiles/*.json");
    return;
  }

  const Profile& p = s_profiles[s_profileIdx];
  for (int i = 0; i < (int)KeyCount; i++) {
    s_keyBtns[i].disabled = !p.has[i];
  }
  for (int i = 0; i < (int)KeyCount; i++) {
    drawKeyButton((KeyId)i, false);
  }
}

static void drawFooter() {
  if (s_screen == Screen::Remote) {
    irSetUniversalRemoteNavLabels();
  } else {
    irSetUniversalBrowseNavLabels();
  }
  irRedrawNavChrome();
}

static void drawAll() {
  irClearBody(FEATURE_BG);
  float v = readBatteryVoltage();
  drawStatusBar(v, true);
  drawToolbar();

  if (s_screen == Screen::Remote) {
    drawInfoPanel();
    drawKeys();
    drawFooter();
    s_uiDrawn = true;
    return;
  }

  drawBrowseHeader();
  redrawBrowseListOnly();
  drawFooter();
  s_uiDrawn = true;
}

static void sendKey(KeyId k) {
  if (s_profiles.empty()) return;
  const Profile& p = s_profiles[s_profileIdx];
  if (!p.has[k]) {
    showNotification("IR", "Key not available in this profile");
    return;
  }

  s_send.begin();
  uint16_t repeat = 0;
  if (p.proto == decode_type_t::SONY || p.proto == decode_type_t::SONY_38K) repeat = 2;

  soundPlay(SoundFx::IrSend); // Mark 1.33 was silent
  if (!s_send.send(p.proto, p.code[k], p.bits, repeat)) {
    showNotification("IR", "Protocol not enabled in build");
  }
}

static void changeProfile(int delta) {
  if (s_profiles.empty()) return;
  soundPlay(SoundFx::Move); // Mark 1.33 click
  int n = (int)s_profiles.size();
  s_profileIdx = (s_profileIdx + delta) % n;
  if (s_profileIdx < 0) s_profileIdx += n;
  drawInfoPanel();
  drawKeys();
}

static void openCategoryBrowser() {
  soundPlay(SoundFx::Select); // Mark 1.33 click
  s_screen = Screen::Category;
  s_listSel = 0;
  rebuildCategoriesAndBrands();
  s_uiDrawn = false;
}

static void reloadUniversalProfiles() {
  soundPlay(SoundFx::Select); // Mark 1.33 click
  refreshProfiles();
  rebuildCategoriesAndBrands();
  s_uiDrawn = false;
}

static void browseBack() {
  soundPlay(SoundFx::Back); // Mark 1.33 click
  if (s_screen == Screen::Category) s_screen = Screen::Remote;
  else if (s_screen == Screen::Brand) s_screen = Screen::Category;
  else if (s_screen == Screen::Profile) s_screen = Screen::Brand;
  s_uiDrawn = false;
}

static void browseSelect() {
  soundPlay(SoundFx::Select); // Mark 1.33 click
  if (s_screen == Screen::Category) {
    if (s_categories.empty()) return;
    s_selectedCategory = s_categories[std::max(0, std::min(s_listSel, (int)s_categories.size() - 1))];
    rebuildBrandsForCategory(s_selectedCategory);
    s_screen = Screen::Brand;
    s_listSel = 0;
    s_uiDrawn = false;
  } else if (s_screen == Screen::Brand) {
    if (s_brands.empty()) return;
    s_selectedBrand = s_brands[std::max(0, std::min(s_listSel, (int)s_brands.size() - 1))];
    rebuildFilteredProfiles();
    s_screen = Screen::Profile;
    s_listSel = 0;
    s_uiDrawn = false;
  } else if (s_screen == Screen::Profile) {
    if (s_filteredProfileIdx.empty()) return;
    int idx = s_filteredProfileIdx[std::max(0, std::min(s_listSel, (int)s_filteredProfileIdx.size() - 1))];
    if (idx >= 0 && idx < (int)s_profiles.size()) {
      s_profileIdx = idx;
      s_screen = Screen::Remote;
      s_uiDrawn = false;
    }
  }
}

static void handleUniversalNavButtons() {
  if (!featureHasTouchNavBar()) {
    return;
  }

  if (s_screen == Screen::Remote) {
    if (isTouchNavButtonPressedEdge(BTN_LEFT)) {
      changeProfile(-1);
    }
    if (isTouchNavButtonPressedEdge(BTN_DOWN)) {
      openCategoryBrowser();
    }
    if (isTouchNavButtonPressedEdge(BTN_UP)) {
      reloadUniversalProfiles();
    }
    if (isTouchNavButtonPressedEdge(BTN_RIGHT)) {
      changeProfile(+1);
    }
    return;
  }

  if (isTouchNavButtonPressedEdge(BTN_LEFT)) {
    browseBack();
  }
  if (isTouchNavButtonPressedEdge(BTN_DOWN)) {
    bumpBrowseSelection(1);
  }
  if (isTouchNavButtonPressedEdge(BTN_UP)) {
    bumpBrowseSelection(-1);
  }
  if (isTouchNavButtonPressedEdge(BTN_RIGHT)) {
    browseSelect();
  }
}

void setup() {
  pauseBackgroundRadioTasks(); // Mark 1.33 like SubGHz: GPIO8/9 contention
  setTouchButtonInputEnabled(true);
  irSetUniversalRemoteNavLabels();
  s_send.begin();
  s_profileIdx = 0;
  s_uiDrawn = false;
  s_screen = Screen::Remote;
  refreshProfiles();
  rebuildCategoriesAndBrands();
  drawAll();
}

void exit() {
  // Mark 1.22: restore shared HAT pins after IR TX use.
#if defined(BOARD_NM_CYD_C5)
  pinMode(IR_TX_PIN, INPUT);           // GPIO8
  pinMode(IR_RX_PIN, OUTPUT);          // GPIO9 = CS
  digitalWrite(IR_RX_PIN, HIGH);
#endif
}

void loop() {
  if (feature_active && (feature_exit_requested || featureExitButtonPressed())) {
    feature_exit_requested = true;
    return;
  }

  if (!s_uiDrawn) drawAll();
  maintainTouchNavBar();
  handleUniversalNavButtons();

  const uint32_t now = millis();
  static uint32_t lastBtnMs = 0;
  static bool prevLeft = false, prevRight = false, prevUp = false, prevDown = false;
  const bool leftNow  = isPhysicalButtonPressed(BTN_LEFT);
  const bool rightNow = isPhysicalButtonPressed(BTN_RIGHT);
  const bool upNow    = isPhysicalButtonPressed(BTN_UP);
  const bool downNow  = isPhysicalButtonPressed(BTN_DOWN);
  constexpr uint32_t kBtnDebounceMs = 320;
  if ((uint32_t)(now - lastBtnMs) > kBtnDebounceMs) {
    if (s_screen == Screen::Remote) {
      if (leftNow && !prevLeft) { changeProfile(-1); lastBtnMs = now; }
      else if (rightNow && !prevRight) { changeProfile(+1); lastBtnMs = now; }
      else if (upNow && !prevUp) { sendKey(VolUp); lastBtnMs = now; }
      else if (downNow && !prevDown) { sendKey(VolDn); lastBtnMs = now; }
    } else {
      if (upNow && !prevUp) { bumpBrowseSelection(-1); lastBtnMs = now; }
      else if (downNow && !prevDown) { bumpBrowseSelection(1); lastBtnMs = now; }
      else if (leftNow && !prevLeft) {
        if (s_screen == Screen::Category) { s_screen = Screen::Remote; }
        else if (s_screen == Screen::Brand) { s_screen = Screen::Category; }
        else if (s_screen == Screen::Profile) { s_screen = Screen::Brand; }
        s_uiDrawn = false; lastBtnMs = now;
      } else if (rightNow && !prevRight) {
        if (s_screen == Screen::Category) {
          if (!s_categories.empty()) {
            s_selectedCategory = s_categories[std::max(0, std::min(s_listSel, (int)s_categories.size()-1))];
            rebuildBrandsForCategory(s_selectedCategory);
            s_screen = Screen::Brand;
            s_listSel = 0;
            s_uiDrawn = false;
            lastBtnMs = now;
          }
        } else if (s_screen == Screen::Brand) {
          if (!s_brands.empty()) {
            s_selectedBrand = s_brands[std::max(0, std::min(s_listSel, (int)s_brands.size()-1))];
            rebuildFilteredProfiles();
            s_screen = Screen::Profile;
            s_listSel = 0;
            s_uiDrawn = false;
            lastBtnMs = now;
          }
        } else if (s_screen == Screen::Profile) {
          if (!s_filteredProfileIdx.empty()) {
            int idx = s_filteredProfileIdx[std::max(0, std::min(s_listSel, (int)s_filteredProfileIdx.size()-1))];
            if (idx >= 0 && idx < (int)s_profiles.size()) {
              s_profileIdx = idx;
              s_screen = Screen::Remote;
              s_uiDrawn = false;
              lastBtnMs = now;
            }
          }
        }
      }
    }
  }
  prevLeft = leftNow;
  prevRight = rightNow;
  prevUp = upNow;
  prevDown = downNow;

  static uint32_t lastTouchMs = 0;
  static bool touchWasDown = false;
  const bool touchNow = isTouchDownDismiss();
  constexpr uint32_t kTouchDebounceMs = 320;
  if (touchNow && !touchWasDown) {
    int x, y;
    touchWasDown = true;
    if (!readTouchXY(x, y)) return;
    if ((uint32_t)(now - lastTouchMs) < kTouchDebounceMs) return;
    lastTouchMs = now;

    if (handleToolbarTouch(x, y)) return;

    if (s_screen == Screen::Remote) {
      int k = FeatureUI::hit(s_keyBtns, (int)KeyCount, x, y);
      if (k >= 0) {
        if (!s_keyBtns[k].disabled) {
          drawKeyButton((KeyId)k, true);
          sendKey((KeyId)k);
          drawKeyButton((KeyId)k, false);
        }
        return;
      }
    } else {

      const int top = listTopY();
      const int rows = listRowsVisible();
      if (y >= top && y < top + rows * LIST_ROW_H) {
        int row = (y - top) / LIST_ROW_H;
        int pageStart = (rows > 0) ? ((s_listSel / rows) * rows) : 0;
        int idx = pageStart + row;
        int max = 0;
        if (s_screen == Screen::Category) max = (int)s_categories.size();
        else if (s_screen == Screen::Brand) max = (int)s_brands.size();
        else if (s_screen == Screen::Profile) max = (int)s_filteredProfileIdx.size();
        if (idx >= 0 && idx < max) {
          s_listSel = idx;
          redrawBrowseListOnly();
          return;
        }
      }
    }
  }

  if (!touchNow) touchWasDown = false;

  delay(10);
  }
}

// ================= Mark 1.34 Mortal TV-B-Gone =================
// Standalone IR-menu feature (menu entry "Mortal TV-B-Gone", below
// Universal Controller -- wiring lives in Mortal-DIV.ino, which calls
// IRMortalTvBgone::setup()/loop()/exit() like the other IR features).
// It is NO longer inside Universal Remote (Mark 1.33 toolbar icon and
// its tap handler were removed from IRUniversalController).
//
// Mortal TV-B-Gone header (1,630 entries, ../tvbgone/) is included in
// exactly this one translation unit. Junk entries (len<10, carrier
// outside 20-60kHz) and protocols with no renderer here are skipped,
// never sent blind; screens show the real sendable count.
//
// Sweep speed (Mark 1.34, no-miss priority): the inter-code gap is
// NOT cut aggressively. kTvbgGapMs = 210ms of silence after every
// code (was 225ms; the database header itself specifies a 200-250ms
// sweep gap, and many raw codes already embed a ~40ms trailing space,
// so the TV usually sees >250ms between distinct codes). A shorter
// gap risks the TV still decoding / the user not stopping in time,
// and a repeated toggle turns the TV back ON. Speed instead comes
// from ordering: QUICK sends universal + common-brand codes first,
// BY BRAND sends only that brand's named codes, FULL is common-first
// across every part. STOP: any tap (incl. the big STOP button and
// the nav bar) stops the sweep; during raw/world sends the touch is
// also polled inside long spaces, so a tap mid-code aborts that code.
// Parsed-protocol sends (NEC/Sony/RC5/... in IRremoteESP8266) cannot
// be interrupted mid-frame without corrupting timing, so they are
// polled immediately before and after (frames are ~25-110ms).
namespace IRMortalTvBgone {

static IRsend s_send(IR_TX_PIN);
static constexpr uint32_t kTvbgGapMs = 210; // see header comment: >=200ms, no-miss

// ---- STOP latch -------------------------------------------------
static bool s_stopLatched = false;
static bool tvbgStopTapped() {
  if (s_stopLatched) return true;
  if (feature_exit_requested || featureExitButtonPressed() ||
      isTouchDownDismiss()) { // ANY tap stops (stop-on-response)
    s_stopLatched = true;
    return true;
  }
  return false;
}

static bool tvbgCarrierOk(uint16_t khz) { return khz >= 20 && khz <= 60; }
// timer_val 0 = non-pulsed (baseband) code: LED held on for each
// mark, no carrier. 18 such world codes were skipped before.
static bool tvbgTimerOk(uint16_t khz) { return khz == 0 || tvbgCarrierOk(khz); }

static bool tvbgWorldOk(const IrCode* c) {
  return c && c->times && c->codes && tvbgTimerOk(c->timer_val) &&
         c->numpairs >= 4 && c->numpairs <= 200 &&
         (c->bitcompression == 2 || c->bitcompression == 3);
}
static bool tvbgParsedOk(const TvbgParsed& e) {
  if (!e.protocol || e.address > 0xFFFF || e.command > 0xFFFF) return false;
  return !strcmp(e.protocol, "NEC") || !strcmp(e.protocol, "NECext") ||
         !strcmp(e.protocol, "Samsung32") || !strcmp(e.protocol, "SIRC") ||
         !strcmp(e.protocol, "SIRC15") || !strcmp(e.protocol, "RC5") ||
         !strcmp(e.protocol, "RC6");
  // RCA / Kaseikyo / Pioneer / NEC42: no renderer here, skipped honestly.
}
static bool tvbgIrdbOk(const TvbgIrdb& e) {
  if (!e.protocol || e.device < 0 || e.device > 255 ||
      e.function > 255 || e.subdevice > 255) {
    return false;
  }
  return !strcmp(e.protocol, "NEC") || !strcmp(e.protocol, "NEC1") ||
         !strcmp(e.protocol, "NECx1") || !strcmp(e.protocol, "NEC2") ||
         !strcmp(e.protocol, "RC5") || !strcmp(e.protocol, "Sony12") ||
         !strcmp(e.protocol, "Sony15") || !strcmp(e.protocol, "JVC") ||
         !strcmp(e.protocol, "Mitsubishi") || !strcmp(e.protocol, "Sharp");
  // RCA family / MCE / Proton / Panasonic / Pioneer / others skipped.
}
/* Pulse validation: a raw entry with a zero duration or no data is
 * corrupt and is rejected, never sent. (Short-but-nonzero marks
 * occur in real codes, so they are not rejected.) */
static bool tvbgRawOk(const uint16_t* data, uint16_t len, uint16_t khz) {
  if (!data || len < 10 || !tvbgCarrierOk(khz)) return false;
  for (uint16_t i = 0; i < len; i++) {
    if (data[i] == 0) return false;
  }
  return true;
}
/* Segmented raw send: durations over 65535us are sent in segments
 * instead of being clamped (world-code spaces reach ~128ms).
 * khz 0 = non-pulsed baseband, driven directly on the TX pin.
 * Mark 1.34 STOP during send: touch is polled inside long spaces
 * (>=12ms, in 6ms chunks) and between huge marks, so a tap mid-code
 * aborts the rest of that code and turns the LED off. Short
 * marks/spaces are never polled -- an SPI touch read between every
 * ~0.5ms duration would stretch the waveform and corrupt codes.
 * Returns true if aborted by STOP.
 * Templated on the duration type so 16-bit raw tables are sent
 * in place at their FULL length: the old copy into a 512-entry
 * buffer silently truncated any raw code over 512 durations
 * while the sweep still counted it as sent. Sending in place
 * also avoids a chunk seam (extra space / carrier re-enable)
 * mid-code, and mark/space parity is the array index as before. */
template <typename DurT>
static bool tvbgSendDurations(const DurT* buf, uint16_t len, uint16_t khz) {
  if (khz == 0) {
    pinMode(IR_TX_PIN, OUTPUT);
    for (uint16_t i = 0; i < len; i++) {
      digitalWrite(IR_TX_PIN, (i & 1) ? LOW : HIGH);
      uint32_t us = buf[i];
      while (us > 6000) {
        delayMicroseconds(6000); us -= 6000;
        if (tvbgStopTapped()) { digitalWrite(IR_TX_PIN, LOW); return true; }
      }
      while (us > 1000) { delayMicroseconds(1000); us -= 1000; }
      if (us) delayMicroseconds((uint16_t)us);
    }
    digitalWrite(IR_TX_PIN, LOW);
    return false;
  }
  s_send.enableIROut(khz);
  for (uint16_t i = 0; i < len; i++) {
    uint32_t us = buf[i];
    if (i & 1) { // space: LED off, safe to poll in long gaps
      while (us > 12000) {
        s_send.space(6000); us -= 6000;
        if (tvbgStopTapped()) { s_send.space(0); return true; }
      }
      s_send.space(us);
    } else { // mark: only poll between huge segments
      while (us > 65535u) {
        s_send.mark(65535); us -= 65535u;
        if (tvbgStopTapped()) { s_send.space(0); return true; }
      }
      if (us) s_send.mark((uint16_t)us);
    }
  }
  s_send.space(0); // LED off if the code ended on a mark
  return false;
}
static bool tvbgSendRaw16(const uint16_t* data, uint16_t len, uint16_t khz) {
  // Full length, never truncated to 512 (see tvbgSendDurations):
  // a code counted as sent in the sweep is the whole code.
  return tvbgSendDurations(data, len, khz);
}
static bool tvbgSendWorld(const IrCode* c) {
  static uint32_t buf[400];
  uint32_t bitPos = 0;
  for (uint16_t i = 0; i < c->numpairs; i++) {
    uint8_t idx = 0;
    for (uint8_t b = 0; b < c->bitcompression; b++) {
      const uint8_t byte = c->codes[bitPos / 8];
      idx = (uint8_t)((idx << 1) | ((byte >> (7 - (bitPos % 8))) & 1));
      bitPos++;
    }
    // times[] holds on/off pairs in 10us units.
    buf[i * 2] = (uint32_t)c->times[idx * 2] * 10u;
    buf[i * 2 + 1] = (uint32_t)c->times[idx * 2 + 1] * 10u;
  }
  return tvbgSendDurations(buf, (uint16_t)(c->numpairs * 2), c->timer_val);
}
static bool tvbgSendWorldRaw(uint16_t i) {
  // Raw universal codes: times[] is the literal us sequence; its
  // length is not in the struct, so take sizeof of each named array
  // (same order as kTvbgWorldRawCodes).
  static const uint16_t kLens[] = {
    (uint16_t)(sizeof(code_universal_most_tvsTimes) / sizeof(uint32_t)),
    (uint16_t)(sizeof(code_universal_panasonicTimes) / sizeof(uint32_t)),
    (uint16_t)(sizeof(code_universal_ehpTimes) / sizeof(uint32_t)),
    (uint16_t)(sizeof(code_universal_generic_fanTimes) / sizeof(uint32_t)),
    (uint16_t)(sizeof(code_universal_projector_freeTimes) / sizeof(uint32_t)),
    (uint16_t)(sizeof(code_universal_projector_onTimes) / sizeof(uint32_t)),
    (uint16_t)(sizeof(code_universal_projector_offTimes) / sizeof(uint32_t)),
    (uint16_t)(sizeof(code_universal_projector_menuTimes) / sizeof(uint32_t)),
    (uint16_t)(sizeof(code_universal_rokuTimes) / sizeof(uint32_t)),
    (uint16_t)(sizeof(code_universal_xiomiTimes) / sizeof(uint32_t)),
    (uint16_t)(sizeof(code_universal_power_rawTimes) / sizeof(uint32_t)),
    (uint16_t)(sizeof(code_universal_power_raw2Times) / sizeof(uint32_t)),
  };
  const RawIrCode* c = kTvbgWorldRawCodes[i];
  // Full length, never truncated to 512: tvbgSendDurations
  // streams the table in place, so no buffer bound applies.
  return tvbgSendDurations(c->times, kLens[i], c->timer_val);
}
static void tvbgSendParsed(const TvbgParsed& e) {
  const uint32_t a = e.address, cmd = e.command;
  if (!strcmp(e.protocol, "NEC")) {
    s_send.sendNEC((a << 24) | ((~a & 0xFF) << 16) | (cmd << 8) | (~cmd & 0xFF), 32);
  } else if (!strcmp(e.protocol, "NECext")) {
    s_send.sendNEC((a << 16) | cmd, 32);
  } else if (!strcmp(e.protocol, "Samsung32")) {
    s_send.sendSAMSUNG((a << 24) | (a << 16) | (cmd << 8) | (~cmd & 0xFF), 32);
  } else if (!strcmp(e.protocol, "SIRC")) {
    s_send.sendSony(s_send.encodeSony(12, (uint16_t)cmd, (uint16_t)a), 12, 2);
  } else if (!strcmp(e.protocol, "SIRC15")) {
    s_send.sendSony(s_send.encodeSony(15, (uint16_t)cmd, (uint16_t)a), 15, 2);
  } else if (!strcmp(e.protocol, "RC5")) {
    s_send.sendRC5(s_send.encodeRC5((uint8_t)a, (uint8_t)cmd, false), kRC5Bits);
  } else if (!strcmp(e.protocol, "RC6")) {
    s_send.sendRC6(s_send.encodeRC6(a, (uint8_t)cmd, kRC6Mode0Bits), kRC6Mode0Bits);
  }
}
static void tvbgSendIrdb(const TvbgIrdb& e) {
  const uint32_t dev = (uint32_t)(e.device & 0xFF);
  const uint32_t fn = e.function;
  if (!strcmp(e.protocol, "NEC") || !strcmp(e.protocol, "NEC1") ||
      !strcmp(e.protocol, "NECx1") || !strcmp(e.protocol, "NEC2")) {
    const uint32_t sub = (e.subdevice < 0) ? (~dev & 0xFF)
                                           : (uint32_t)(e.subdevice & 0xFF);
    s_send.sendNEC((dev << 24) | (sub << 16) | (fn << 8) | (~fn & 0xFF), 32);
  } else if (!strcmp(e.protocol, "RC5")) {
    s_send.sendRC5(s_send.encodeRC5((uint8_t)dev, (uint8_t)fn, false), kRC5Bits);
  } else if (!strcmp(e.protocol, "Sony12")) {
    s_send.sendSony(s_send.encodeSony(12, (uint16_t)fn, (uint16_t)dev), 12, 2);
  } else if (!strcmp(e.protocol, "Sony15")) {
    s_send.sendSony(s_send.encodeSony(15, (uint16_t)fn, (uint16_t)dev), 15, 2);
  } else if (!strcmp(e.protocol, "JVC")) {
    s_send.sendJVC(s_send.encodeJVC((uint8_t)dev, (uint8_t)fn), 16);
  } else if (!strcmp(e.protocol, "Mitsubishi")) {
    s_send.sendMitsubishi((dev << 8) | fn, 16); // best-effort rendering
  } else if (!strcmp(e.protocol, "Sharp")) {
    s_send.sendSharp((uint16_t)dev, (uint16_t)fn);
  }
}
/* Sendable index lists, built once and cached (counts come from
 * the list sizes). The sweep then iterates only sendable codes:
 * no per-code protocol strcmp / validation / String allocation. */
struct TvbgIndex {
  std::vector<uint16_t> world, worldRaw, modernParsed, modernRaw;
  std::vector<uint16_t> extParsed, irdb, extRaw;
  bool built = false;
};
static TvbgIndex s_tvbgIndex;
static const TvbgIndex& tvbgIndex() {
  if (!s_tvbgIndex.built) {
    for (uint16_t i = 0; i < kTvbgWorldCodesCount; i++)
      if (tvbgWorldOk(kTvbgWorldCodes[i])) s_tvbgIndex.world.push_back(i);
    for (uint16_t i = 0; i < kTvbgWorldRawCodesCount; i++)
      if (tvbgTimerOk(kTvbgWorldRawCodes[i]->timer_val)) s_tvbgIndex.worldRaw.push_back(i);
    for (uint16_t i = 0; i < kTvbgModernParsedCount; i++)
      if (tvbgParsedOk(kTvbgModernParsed[i])) s_tvbgIndex.modernParsed.push_back(i);
    for (uint16_t i = 0; i < kTvbgModernRawCount; i++)
      if (tvbgRawOk(kTvbgModernRaw[i].data, kTvbgModernRaw[i].len, kTvbgModernRaw[i].khz))
        s_tvbgIndex.modernRaw.push_back(i);
    for (uint16_t i = 0; i < kTvbgExtendedParsedCount; i++)
      if (tvbgParsedOk(kTvbgExtendedParsed[i])) s_tvbgIndex.extParsed.push_back(i);
    for (uint16_t i = 0; i < sizeof(kTvbgIrdb) / sizeof(kTvbgIrdb[0]); i++)
      if (tvbgIrdbOk(kTvbgIrdb[i])) s_tvbgIndex.irdb.push_back(i);
    for (uint16_t i = 0; i < kTvbgExtendedRawCount; i++)
      if (tvbgRawOk(kTvbgExtendedRaw[i].data, kTvbgExtendedRaw[i].len, kTvbgExtendedRaw[i].khz))
        s_tvbgIndex.extRaw.push_back(i);
    s_tvbgIndex.built = true;
  }
  return s_tvbgIndex;
}
static uint16_t tvbgCountSendable(bool full) {
  const TvbgIndex& ix = tvbgIndex();
  uint16_t n = (uint16_t)(ix.world.size() + ix.worldRaw.size() +
                          ix.modernParsed.size() + ix.modernRaw.size() +
                          ix.extParsed.size());
  if (full) n = (uint16_t)(n + ix.irdb.size() + ix.extRaw.size());
  return n;
}

static void tvbgDrawButton(int x, int y, int w, int h, const char* label,
                           const char* sub, bool filled) {
  // Organized Mortal DIV button: chamfer panel, left label, sub below.
  if (filled) { tft.fillRect(x+6,y,w-12,h,GREEN); tft.fillRect(x,y+6,w,h-12,GREEN);
    tft.drawLine(x,y+6,x+6,y,MortalUI::YELLOW); tft.drawLine(x+w-7,y,x+w-1,y+6,MortalUI::YELLOW);
  } else MortalUI::panel(x,y,w,h,false);
  tft.setTextFont(1); tft.setTextSize(2);
  tft.setTextColor(filled?BLACK:GREEN, filled?GREEN:MortalUI::PANEL);
  if (h < 36) sub = nullptr;
  tft.setCursor(w<80?x+8:x+16, y+(sub?6:h/2-8)); tft.print(label);
  if (sub) { tft.setTextSize(1);
    tft.setTextColor(filled?BLACK:MortalUI::CYAN, filled?GREEN:MortalUI::PANEL);
    tft.setCursor(x+17, y+h-14); tft.print(sub); }
  tft.setTextSize(1);
}
static void tvbgFrame() {
  const int bottom = irContentBottom();
  MortalUI::gridBg(20,bottom);
  drawStatusBar(readBatteryVoltage(), true);
}
static void tvbgTitle(const char* sub) {
  MortalUI::glitchText(36,26,"TV-B-GONE",2);
  tft.setTextFont(1); tft.setTextSize(1);
  tft.setTextColor(MortalUI::CYAN,UI_BG); tft.setCursor(37,45); tft.print(sub);
  MortalUI::chip(176,26,"IR",MortalUI::YELLOW);
  tft.drawFastHLine(0,56,240,GREEN); tft.drawFastHLine(0,57,72,MortalUI::CYAN); tft.drawFastHLine(168,57,72,MortalUI::YELLOW);
}
static void tvbgHatNotice(int y, bool big) {
  if (big) { MortalUI::panel(44,y,152,26,true);
    tft.setTextFont(1); tft.setTextSize(2); tft.setTextColor(GREEN,MortalUI::PANEL);
    tft.setCursor((240-tft.textWidth("Switch 1 = IR",2))/2,y+5); tft.print("Switch 1 = IR"); tft.setTextSize(1);
  } else { tft.setTextFont(1); tft.setTextSize(1); tft.setTextColor(MortalUI::YELLOW,UI_BG);
    tft.setCursor((240-tft.textWidth("Switch 1 = IR",1))/2,y); tft.print("Switch 1 = IR"); }
}

// ---- Brands -----------------------------------------------------
// Common-first order (global + Bangladesh-common brands that actually
// exist in the database; Walton/Singer have no codes in it, so they
// are not listed -- a 0-code button would be a lie).
static const char* const kCommonBrands[] = {
  "Samsung", "LG", "Sony", "Panasonic", "Philips", "Sharp",
  "Toshiba", "Hisense", "TCL", "Xiaomi", "Hitachi", "JVC",
  "Akai", "RCA", "Grundig", "Vizio", "Sanyo", "Mitsubishi",
  "Pioneer", "Daewoo", "Emerson", "Insignia", "Haier", "Konka",
  "Skyworth", "AOC", "NEC", "Loewe", "Metz", "Thomson",
  "Roku", "Amazon",
};
static constexpr int kCommonBrandCount =
    (int)(sizeof(kCommonBrands) / sizeof(kCommonBrands[0]));

static bool tvbgEqCi(const char* a, const char* b) {
  if (!a || !b) return false;
  while (*a && *b) {
    char ca = *a++, cb = *b++;
    if (ca >= 'A' && ca <= 'Z') ca = (char)(ca - 'A' + 'a');
    if (cb >= 'A' && cb <= 'Z') cb = (char)(cb - 'A' + 'a');
    if (ca != cb) return false;
  }
  return *a == *b;
}
// Normalise the few non-brand names in the universal raw list.
static const char* tvbgBrandNorm(const char* brand) {
  if (!brand) return "unknown";
  if (tvbgEqCi(brand, "xiomi")) return "Xiaomi"; // database spelling
  if (tvbgEqCi(brand, "panasonic")) return "Panasonic";
  if (tvbgEqCi(brand, "roku")) return "Roku";
  return brand;
}
static int tvbgBrandRank(const char* brand) {
  brand = tvbgBrandNorm(brand);
  for (int i = 0; i < kCommonBrandCount; i++)
    if (tvbgEqCi(brand, kCommonBrands[i])) return i;
  return 999;
}
static bool tvbgBrandMatch(const char* brand, const char* want) {
  return tvbgEqCi(tvbgBrandNorm(brand), want);
}
static bool tvbgContainsCi(const char* hay, const char* needle) {
  if (!hay || !needle || !*needle) return false;
  for (const char* p = hay; *p; p++) {
    const char* a = p; const char* b = needle;
    while (*a && *b) {
      char ca = *a++, cb = *b++;
      if (ca >= 'A' && ca <= 'Z') ca = (char)(ca - 'A' + 'a');
      if (cb >= 'A' && cb <= 'Z') cb = (char)(cb - 'A' + 'a');
      if (ca != cb) break;
    }
    if (!*b) return true;
  }
  return false;
}

// ---- Sweep plan -------------------------------------------------
enum class TvbgKind : uint8_t {
  World, WorldRaw, ModernParsed, ModernRaw, ExtParsed, Irdb, ExtRaw
};
struct TvbgItem {
  TvbgKind kind;
  uint16_t idx;
  uint16_t tier;
  uint16_t rank;
  uint16_t sub;
  uint16_t seq;
};
enum class TvbgMode : uint8_t { Quick, Full, Brand };

static const char* tvbgItemBrand(const TvbgItem& it) {
  switch (it.kind) {
    case TvbgKind::World:        return kTvbgWorldCodesMeta[it.idx].brand;
    case TvbgKind::WorldRaw:     return tvbgBrandNorm(kTvbgWorldRawCodesMeta[it.idx].brand ? kTvbgWorldRawCodesMeta[it.idx].brand : "");
    case TvbgKind::ModernParsed: return kTvbgModernParsed[it.idx].brand;
    case TvbgKind::ModernRaw:    return kTvbgModernRaw[it.idx].brand;
    case TvbgKind::ExtParsed:    return kTvbgExtendedParsed[it.idx].brand;
    case TvbgKind::Irdb:         return kTvbgIrdb[it.idx].brand;
    case TvbgKind::ExtRaw:       return kTvbgExtendedRaw[it.idx].brand;
  }
  return "unknown";
}
static void tvbgItemDetail(const TvbgItem& it, char* buf, size_t bufLen) {
  switch (it.kind) {
    case TvbgKind::World:
      snprintf(buf, bufLen, "P1 %s", kTvbgWorldCodesMeta[it.idx].model ? kTvbgWorldCodesMeta[it.idx].model : ""); break;
    case TvbgKind::WorldRaw:
      snprintf(buf, bufLen, "P1 universal %s", kTvbgWorldRawCodesMeta[it.idx].brand ? kTvbgWorldRawCodesMeta[it.idx].brand : ""); break;
    case TvbgKind::ModernParsed:
      snprintf(buf, bufLen, "P2 %s", kTvbgModernParsed[it.idx].protocol ? kTvbgModernParsed[it.idx].protocol : ""); break;
    case TvbgKind::ModernRaw:
      snprintf(buf, bufLen, "P2 raw %ukHz", (unsigned)kTvbgModernRaw[it.idx].khz); break;
    case TvbgKind::ExtParsed:
      snprintf(buf, bufLen, "P5 %s", kTvbgExtendedParsed[it.idx].protocol ? kTvbgExtendedParsed[it.idx].protocol : ""); break;
    case TvbgKind::Irdb:
      snprintf(buf, bufLen, "P3 %s %s",
               kTvbgIrdb[it.idx].protocol ? kTvbgIrdb[it.idx].protocol : "",
               kTvbgIrdb[it.idx].name ? kTvbgIrdb[it.idx].name : ""); break;
    case TvbgKind::ExtRaw:
      snprintf(buf, bufLen, "P4 %s %s",
               kTvbgExtendedRaw[it.idx].model ? kTvbgExtendedRaw[it.idx].model : "",
               kTvbgExtendedRaw[it.idx].name ? kTvbgExtendedRaw[it.idx].name : ""); break;
  }
}
static bool tvbgSendItem(const TvbgItem& it) { // true = aborted by STOP
  switch (it.kind) {
    case TvbgKind::World:     return tvbgSendWorld(kTvbgWorldCodes[it.idx]);
    case TvbgKind::WorldRaw:  return tvbgSendWorldRaw(it.idx);
    case TvbgKind::ModernRaw: return tvbgSendRaw16(kTvbgModernRaw[it.idx].data,
                                                   kTvbgModernRaw[it.idx].len,
                                                   kTvbgModernRaw[it.idx].khz);
    case TvbgKind::ExtRaw:    return tvbgSendRaw16(kTvbgExtendedRaw[it.idx].data,
                                                   kTvbgExtendedRaw[it.idx].len,
                                                   kTvbgExtendedRaw[it.idx].khz);
    case TvbgKind::ModernParsed: tvbgSendParsed(kTvbgModernParsed[it.idx]); break;
    case TvbgKind::ExtParsed:    tvbgSendParsed(kTvbgExtendedParsed[it.idx]); break;
    case TvbgKind::Irdb:         tvbgSendIrdb(kTvbgIrdb[it.idx]); break;
  }
  return tvbgStopTapped(); // parsed frame done: honour a tap during it
}

// Build the ordered plan. Tiers: 0 universal TV raw, 1 common-brand
// named, 2 classic world list (brand unknown), 3 other modern/unknown,
// 4 remaining named (Full only). Quick = tiers 0-3 over Parts 1+2+5
// (same sendable set as Mark 1.33 Quick, common brands first);
// Full adds Parts 3+4, common brands in tier 1 with the rest;
// Brand = only that brand's named codes, toggle before off before on.
static std::vector<TvbgItem> tvbgBuildPlan(TvbgMode mode, const char* brand) {
  const TvbgIndex& ix = tvbgIndex();
  std::vector<TvbgItem> plan;
  plan.reserve(tvbgCountSendable(mode == TvbgMode::Full));
  uint16_t seq = 0;
  auto add = [&](TvbgKind kind, uint16_t idx, uint16_t tier,
                 uint16_t rank, uint16_t sub) {
    plan.push_back(TvbgItem{kind, idx, tier, rank, sub, seq++});
  };
  auto namedTier = [&](const char* b) -> uint16_t {
    return tvbgBrandRank(b) < 999 ? 1 : 4;
  };
  auto extSub = [&](uint16_t i) -> uint16_t {
    const char* name = kTvbgExtendedRaw[i].name;
    if (tvbgContainsCi(name, "toggle")) return 30;
    if (tvbgContainsCi(name, "off")) return 31;
    if (tvbgContainsCi(name, "on")) return 32;
    return 31;
  };

  if (mode == TvbgMode::Brand) {
    for (uint16_t i : ix.worldRaw)
      if (tvbgBrandMatch(kTvbgWorldRawCodesMeta[i].brand, brand))
        add(TvbgKind::WorldRaw, i, 0, 0, 0);
    for (uint16_t i : ix.modernParsed)
      if (tvbgBrandMatch(kTvbgModernParsed[i].brand, brand))
        add(TvbgKind::ModernParsed, i, 1, 0, 0);
    for (uint16_t i : ix.modernRaw)
      if (tvbgBrandMatch(kTvbgModernRaw[i].brand, brand))
        add(TvbgKind::ModernRaw, i, 1, 0, 1);
    for (uint16_t i : ix.irdb)
      if (tvbgBrandMatch(kTvbgIrdb[i].brand, brand))
        add(TvbgKind::Irdb, i, 1, 0, 2);
    // ExtParsed was missing here (and in tvbgBrandCount) although
    // Quick/Full send it: a brand's extended parsed codes were
    // neither counted on its chip nor swept in BY BRAND mode.
    for (uint16_t i : ix.extParsed)
      if (tvbgBrandMatch(kTvbgExtendedParsed[i].brand, brand))
        add(TvbgKind::ExtParsed, i, 1, 0, 2);
    for (uint16_t i : ix.extRaw)
      if (tvbgBrandMatch(kTvbgExtendedRaw[i].brand, brand))
        add(TvbgKind::ExtRaw, i, 1, 0, extSub(i));
  } else {
    const bool full = (mode == TvbgMode::Full);
    // Tier 0: universal TV raw first, in this order; the fan /
    // projector / menu / power_raw universals go to tier 3.
    static const char* const kUniversalFirst[] = {
      "most_tvs", "panasonic", "roku", "xiomi",
    };
    for (const char* want : kUniversalFirst)
      for (uint16_t i : ix.worldRaw)
        if (tvbgEqCi(kTvbgWorldRawCodesMeta[i].brand, want))
          add(TvbgKind::WorldRaw, i, 0, 0, 0);
    for (uint16_t i : ix.modernParsed) {
      const int r = tvbgBrandRank(kTvbgModernParsed[i].brand);
      add(TvbgKind::ModernParsed, i, r < 999 ? 1 : 3, (uint16_t)r, 0);
    }
    for (uint16_t i : ix.modernRaw) {
      const int r = tvbgBrandRank(kTvbgModernRaw[i].brand);
      add(TvbgKind::ModernRaw, i, r < 999 ? 1 : 3, (uint16_t)r, 1);
    }
    if (full) {
      for (uint16_t i : ix.irdb) {
        const int r = tvbgBrandRank(kTvbgIrdb[i].brand);
        add(TvbgKind::Irdb, i, namedTier(kTvbgIrdb[i].brand), (uint16_t)r, 2);
      }
      for (uint16_t i : ix.extRaw) {
        const int r = tvbgBrandRank(kTvbgExtendedRaw[i].brand);
        add(TvbgKind::ExtRaw, i, namedTier(kTvbgExtendedRaw[i].brand),
            (uint16_t)r, extSub(i));
      }
    }
    for (uint16_t i : ix.world)
      add(TvbgKind::World, i, 2, 999, 0);
    for (uint16_t i : ix.extParsed)
      add(TvbgKind::ExtParsed, i, 3, 999, 2);
    for (uint16_t i : ix.worldRaw) {
      bool first = false;
      for (const char* want : kUniversalFirst)
        if (tvbgEqCi(kTvbgWorldRawCodesMeta[i].brand, want)) first = true;
      if (!first) add(TvbgKind::WorldRaw, i, 3, 999, 3);
    }
  }
  std::stable_sort(plan.begin(), plan.end(),
                   [](const TvbgItem& a, const TvbgItem& b) {
                     if (a.tier != b.tier) return a.tier < b.tier;
                     if (a.rank != b.rank) return a.rank < b.rank;
                     if (a.sub != b.sub) return a.sub < b.sub;
                     return a.seq < b.seq;
                   });
  return plan;
}
static uint16_t tvbgBrandCount(const char* brand) {
  const TvbgIndex& ix = tvbgIndex();
  uint16_t n = 0;
  for (uint16_t i : ix.worldRaw)
    if (tvbgBrandMatch(kTvbgWorldRawCodesMeta[i].brand, brand)) n++;
  for (uint16_t i : ix.modernParsed)
    if (tvbgBrandMatch(kTvbgModernParsed[i].brand, brand)) n++;
  for (uint16_t i : ix.modernRaw)
    if (tvbgBrandMatch(kTvbgModernRaw[i].brand, brand)) n++;
  for (uint16_t i : ix.irdb)
    if (tvbgBrandMatch(kTvbgIrdb[i].brand, brand)) n++;
  for (uint16_t i : ix.extParsed) // keep chip count == Brand plan size
    if (tvbgBrandMatch(kTvbgExtendedParsed[i].brand, brand)) n++;
  for (uint16_t i : ix.extRaw)
    if (tvbgBrandMatch(kTvbgExtendedRaw[i].brand, brand)) n++;
  return n;
}

// ---- Feature state ----------------------------------------------
enum class Screen : uint8_t { Entry, Brands, Result };
static Screen s_screen = Screen::Entry;
static int s_brandPage = 0;
static TvbgMode s_lastMode = TvbgMode::Quick;
static const char* s_lastBrand = nullptr;
static uint16_t s_lastDone = 0, s_lastTotal = 0;
static bool s_lastStopped = false;
static char s_lastWhat[48] = "";
static bool s_touchWasDown = false;
static uint16_t s_brandCounts[kCommonBrandCount] = {};
static int s_brandList[kCommonBrandCount] = {};
static int s_brandListCount = 0;
static uint32_t s_rainMs = 0;
static uint32_t s_rainSeed = 0x2F6E2B1u;

static void tvbgNavEntry() {
  setTouchNavLabels("Back", "Brand", "Exit", "Full", "Quick");
  irRedrawNavChrome();
}
static void tvbgNavBrands() {
  setTouchNavLabels("Back", "Page+", "Exit", "Page-", "Quick");
  irRedrawNavChrome();
}
static void tvbgNavResult() {
  setTouchNavLabels("Back", nullptr, "Exit", nullptr, "Again");
  irRedrawNavChrome();
}

// Entry button geometry (shared by draw + hit test).
static void tvbgEntryButtons(int& top, int& h, int& gap) {
  const int bottom = irContentBottom();
  top = 132; gap = 6;
  h = (bottom - top - 10 - 2 * gap) / 3;
  if (h > 44) h = 44;
  if (h < 30) h = 30;
}
static void drawEntry() {
  tvbgFrame();
  tvbgTitle("MORTAL // TV POWER SWEEP");
  // Back tap zone, top-left inside the frame.
  tft.setTextFont(1); tft.setTextSize(2);
  tft.setTextColor(GREEN, FEATURE_BG);
  tft.setCursor(12, 30); tft.print("<"); // back tap zone
  tft.setTextSize(1);
  tvbgHatNotice(66, true);
  tft.setTextFont(1); tft.setTextSize(1);
  tft.setTextColor(MortalUI::YELLOW, UI_BG);
  const char* warn = "STOP the moment the TV reacts!";
  tft.setCursor((240 - tft.textWidth(warn, 1)) / 2, 100);
  tft.print(warn);
  char counts[48];
  snprintf(counts, sizeof(counts), "%u sendable - junk skipped",
           (unsigned)tvbgCountSendable(true));
  tft.setTextColor(LIGHT_GRAY, FEATURE_BG);
  tft.setCursor((240 - tft.textWidth(counts, 1)) / 2, 112);
  tft.print(counts);
  int top, h, gap;
  tvbgEntryButtons(top, h, gap);
  char label[24];
  snprintf(label, sizeof(label), "QUICK %u", (unsigned)tvbgCountSendable(false));
  tvbgDrawButton(20, top, 200, h, label, "common brands first", false);
  tvbgDrawButton(20, top + h + gap, 200, h, "BY BRAND",
                 "Samsung - LG - Sony - more", false);
  snprintf(label, sizeof(label), "FULL %u", (unsigned)tvbgCountSendable(true));
  tvbgDrawButton(20, top + 2 * (h + gap), 200, h, label,
                 "every sendable code", false);
  tvbgNavEntry();
}

// Subtle Matrix rain in the side margins only (entry idle).
static void tvbgRainTick() {
  const uint32_t now = millis();
  if (now - s_rainMs < 110) return;
  s_rainMs = now;
  const int bottom = irContentBottom();
  for (int k = 0; k < 3; k++) {
    s_rainSeed = s_rainSeed * 1664525u + 1013904223u;
    const int x = (s_rainSeed & 1) ? 224 : 11;
    const int y = 40 + (int)((s_rainSeed >> 8) % (uint32_t)(bottom - 56));
    tft.fillRect(x, y, 6, 8, UI_BG);
    tft.setTextFont(1); tft.setTextSize(1);
    tft.setTextColor((s_rainSeed & 2) ? DARK_GRAY : LIGHT_GRAY, FEATURE_BG);
    tft.setCursor(x, y);
    tft.print((s_rainSeed & 4) ? "1" : "0");
  }
}

// Brand chips: 2 columns, common-first, paged. Only brands with at
// least one sendable named code are shown, with the real count.
static int tvbgBrandRows() {
  const int bottom = irContentBottom();
  int rows = (bottom - 88 - 46) / 33;
  if (rows < 2) rows = 2;
  if (rows > 6) rows = 6;
  return rows;
}
static int tvbgBrandPages() {
  const int per = tvbgBrandRows() * 2;
  const int n = s_brandListCount > 0 ? s_brandListCount : 1;
  return (n + per - 1) / per;
}
static void drawBrands() {
  tvbgFrame();
  tvbgTitle("SELECT BRAND");
  tft.setTextFont(1); tft.setTextSize(2);
  tft.setTextColor(GREEN, FEATURE_BG);
  tft.setCursor(12, 30); tft.print("<"); // back tap zone
  tft.setTextSize(1);
  tvbgHatNotice(74, false);
  const int rows = tvbgBrandRows();
  const int per = rows * 2;
  const int pages = tvbgBrandPages();
  if (s_brandPage >= pages) s_brandPage = pages - 1;
  if (s_brandPage < 0) s_brandPage = 0;
  for (int slot = 0; slot < per; slot++) {
    const int pos = s_brandPage * per + slot;
    if (pos >= s_brandListCount) break;
    const int idx = s_brandList[pos];
    const int col = slot % 2, row = slot / 2;
    const int x = 14 + col * 110, y = 88 + row * 33;
    MortalUI::panel(x, y, 102, 28, slot%2==0);
    tft.setTextFont(1); tft.setTextSize(1);
    tft.setTextColor(GREEN, MortalUI::PANEL);
    tft.setCursor(x + 7, y + 10);
    tft.print(kCommonBrands[idx]);
    char cnt[8];
    snprintf(cnt, sizeof(cnt), "%u", (unsigned)s_brandCounts[idx]);
    tft.setTextColor(MortalUI::YELLOW, MortalUI::PANEL);
    tft.setCursor(x + 102 - 7 - tft.textWidth(cnt, 1), y + 10);
    tft.print(cnt);
  }
  const int bottom = irContentBottom();
  char page[16];
  snprintf(page, sizeof(page), "%d/%d", s_brandPage + 1, pages);
  tvbgDrawButton(14, bottom - 42, 62, 34, "PREV", nullptr, false);
  tft.setTextFont(1); tft.setTextSize(1);
  tft.setTextColor(LIGHT_GRAY, FEATURE_BG);
  tft.setCursor((240 - tft.textWidth(page, 1)) / 2, bottom - 28);
  tft.print(page);
  tvbgDrawButton(164, bottom - 42, 62, 34, "NEXT", nullptr, false);
  tvbgNavBrands();
}

static void drawResult() {
  tvbgFrame();
  tvbgTitle(s_lastMode == TvbgMode::Brand && s_lastBrand ? s_lastBrand
          : s_lastMode == TvbgMode::Full ? "FULL SWEEP" : "QUICK SWEEP");
  tft.setTextFont(1); tft.setTextSize(2);
  tft.setTextColor(GREEN, FEATURE_BG);
  const char* big = s_lastStopped ? "STOPPED" : "DONE";
  tft.setCursor((240 - tft.textWidth(big, 2)) / 2, 84);
  tft.print(big);
  tft.setTextSize(1); tft.setTextColor(UI_TEXT, FEATURE_BG);
  char line[56];
  snprintf(line, sizeof(line), "Sent %u/%u codes",
           (unsigned)s_lastDone, (unsigned)s_lastTotal);
  tft.setCursor((240 - tft.textWidth(line, 1)) / 2, 116);
  tft.print(line);
  if (s_lastWhat[0]) {
    char clipped[40];
    snprintf(clipped, sizeof(clipped), "%.38s", s_lastWhat);
    tft.setTextColor(LIGHT_GRAY, FEATURE_BG);
    tft.setCursor((240 - tft.textWidth(clipped, 1)) / 2, 132);
    tft.print(clipped);
  }
  const int bottom = irContentBottom();
  tvbgDrawButton(20, bottom - 104, 200, 42, "AGAIN", "same sweep", false);
  tvbgDrawButton(20, bottom - 54, 200, 42, "MENU", "back to Mortal TV-B-Gone", false);
  tvbgNavResult();
}

// Blocking sweep (timing + stop polling); returns to Result screen.
static void runSweep(TvbgMode mode, const char* brand) {
  s_lastMode = mode;
  s_lastBrand = brand;
  std::vector<TvbgItem> plan = tvbgBuildPlan(mode, brand);
  const uint16_t total = (uint16_t)plan.size();
  s_lastTotal = total;
  s_lastDone = 0;
  s_lastStopped = false;
  s_lastWhat[0] = '\0';
  if (total == 0) { // e.g. brand with no sendable named codes
    soundPlay(SoundFx::Error);
    s_screen = Screen::Result;
    drawResult();
    return;
  }
  pauseBackgroundRadioTasks(); // IR TX: no bg radio fight (GPIO8/9)
  s_send.begin();
  soundPlay(SoundFx::ScanStart);

  const int bottom = irContentBottom();
  tvbgFrame();
  tvbgTitle(mode == TvbgMode::Brand && brand ? brand
          : mode == TvbgMode::Full ? "FULL - common first"
                                   : "QUICK - common first");
  tvbgHatNotice(76, false);
  tft.setTextFont(1); tft.setTextSize(1);
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  const char* warn = "Tap ANYWHERE / STOP when TV reacts";
  tft.setCursor((240 - tft.textWidth(warn, 1)) / 2, 90);
  tft.print(warn);
  const char* warn2 = "twice = TV back ON";
  tft.setTextColor(LIGHT_GRAY, FEATURE_BG);
  tft.setCursor((240 - tft.textWidth(warn2, 1)) / 2, 102);
  tft.print(warn2);
  tft.fillRect(20, 168, 200, 8, FG_Dark);
  tft.drawRect(20, 168, 200, 8, LINE_Dark);
  tvbgDrawButton(20, bottom - 74, 200, 62, "STOP", "any tap stops", true);
  setTouchNavLabels("STOP", "STOP", "STOP", "STOP", "STOP");
  irRedrawNavChrome();
  waitTouchLift(); // the starting tap must not stop the sweep
  s_stopLatched = false;
  s_touchWasDown = false;

  const uint32_t t0 = millis();
  bool stopped = false;
  for (uint16_t n = 0; n < total; n++) {
    if (tvbgStopTapped()) { stopped = true; break; }
    const TvbgItem& it = plan[n];
    // Progress BEFORE sending: x/total + brand/model of this code.
    MortalUI::gridBg(116,164); MortalUI::panel(12,116,216,48,true);
    tft.setTextFont(1); tft.setTextSize(2);
    tft.setTextColor(GREEN, MortalUI::PANEL);
    char prog[24];
    snprintf(prog, sizeof(prog), "%u/%u", (unsigned)(n + 1), (unsigned)total);
    tft.setCursor(20, 118);
    tft.print(prog);
    if (n >= 2) { // rough ETA from the real pace so far
      const uint32_t elapsed = millis() - t0;
      const uint32_t remain = (uint32_t)(total - n) * elapsed / n;
      char eta[20];
      snprintf(eta, sizeof(eta), "~%u:%02u left",
               (unsigned)(remain / 60000), (unsigned)((remain / 1000) % 60));
      tft.setTextSize(1); tft.setTextColor(LIGHT_GRAY, MortalUI::PANEL);
      tft.setCursor(220 - tft.textWidth(eta, 1), 124);
      tft.print(eta);
    }
    char detail[64];
    tvbgItemDetail(it, detail, sizeof(detail));
    snprintf(s_lastWhat, sizeof(s_lastWhat), "%s %s",
             tvbgItemBrand(it), detail);
    tft.setTextSize(1); tft.setTextColor(UI_TEXT, MortalUI::PANEL);
    tft.setCursor(20, 142);
    char clipped[40];
    snprintf(clipped, sizeof(clipped), "%.34s", s_lastWhat);
    tft.print(clipped);
    const int barW = (int)((uint32_t)(n + 1) * 198 / total);
    if (barW > 0) tft.fillRect(21, 169, barW, 6, GREEN);

    const bool aborted = tvbgSendItem(it);
    s_lastDone = (uint16_t)(n + 1);
    if (aborted || tvbgStopTapped()) { stopped = true; break; }
    if (n + 1 >= total) break;
    // Safe gap: >=200ms silence after every code (see header note).
    const uint32_t until = millis() + kTvbgGapMs;
    while ((int32_t)(millis() - until) < 0) {
      if (tvbgStopTapped()) { stopped = true; break; }
      delay(5);
    }
    if (stopped) break;
  }
  s_lastStopped = stopped;
  digitalWrite(IR_TX_PIN, LOW); // LED off whatever happened
  soundPlay(stopped ? SoundFx::Back : SoundFx::Success);
  waitTouchLift(); // stop tap must not leak into the result screen
  s_touchWasDown = false;
  s_screen = Screen::Result;
  drawResult();
}

static void goEntry() {
  s_screen = Screen::Entry;
  drawEntry();
}
static void goBrands() {
  s_screen = Screen::Brands;
  drawBrands();
}

void setup() {
  pauseBackgroundRadioTasks(); // like Universal: GPIO8/9 contention
  setTouchButtonInputEnabled(true);
  s_send.begin();
  (void)tvbgIndex(); // build sendable index once, counts are real
  s_brandListCount = 0;
  for (int i = 0; i < kCommonBrandCount; i++) {
    s_brandCounts[i] = tvbgBrandCount(kCommonBrands[i]);
    if (s_brandCounts[i] > 0) s_brandList[s_brandListCount++] = i;
  }
  s_brandPage = 0;
  s_touchWasDown = false;
  s_stopLatched = false;
  soundPlay(SoundFx::Select);
  goEntry();
}

void exit() {
  // Idempotent: LED off + restore shared HAT pins after IR TX use.
  digitalWrite(IR_TX_PIN, LOW);
#if defined(BOARD_NM_CYD_C5)
  pinMode(IR_TX_PIN, INPUT);           // GPIO8
  pinMode(IR_RX_PIN, OUTPUT);          // GPIO9 = CS
  digitalWrite(IR_RX_PIN, HIGH);
#endif
}

void loop() {
  if (feature_active && (feature_exit_requested || featureExitButtonPressed())) {
    feature_exit_requested = true;
    return;
  }
  maintainTouchNavBar();

  // Touch-nav slots (labels set per screen).
  if (featureHasTouchNavBar()) {
    if (isTouchNavButtonPressedEdge(BTN_LEFT)) { // Back
      soundPlay(SoundFx::Back);
      if (s_screen == Screen::Entry) feature_exit_requested = true;
      else goEntry();
      return;
    }
    if (isTouchNavButtonPressedEdge(BTN_DOWN)) {
      if (s_screen == Screen::Entry) { soundPlay(SoundFx::Select); goBrands(); }
      else if (s_screen == Screen::Brands) {
        s_brandPage = (s_brandPage + 1) % tvbgBrandPages();
        soundPlay(SoundFx::Move); drawBrands();
      }
      return;
    }
    if (isTouchNavButtonPressedEdge(BTN_UP)) {
      if (s_screen == Screen::Entry) { runSweep(TvbgMode::Full, nullptr); }
      else if (s_screen == Screen::Brands) {
        s_brandPage = (s_brandPage + tvbgBrandPages() - 1) % tvbgBrandPages();
        soundPlay(SoundFx::Move); drawBrands();
      }
      return;
    }
    if (isTouchNavButtonPressedEdge(BTN_RIGHT)) {
      if (s_screen == Screen::Result) runSweep(s_lastMode, s_lastBrand);
      else runSweep(TvbgMode::Quick, nullptr);
      return;
    }
  }

  // Screen taps (edge only, one action per touch).
  const bool down = isTouchDownDismiss();
  if (down && !s_touchWasDown) {
    int x, y;
    if (readTouchXY(x, y)) {
      s_touchWasDown = true;
      const int bottom = irContentBottom();
      if (s_screen == Screen::Entry) {
        int top, h, gap;
        tvbgEntryButtons(top, h, gap);
        if (x < 44 && y >= 32 && y < 72) { // back icon
          soundPlay(SoundFx::Back);
          feature_exit_requested = true;
          return;
        }
        if (x >= 20 && x < 220) {
          if (y >= top && y < top + h) { runSweep(TvbgMode::Quick, nullptr); return; }
          if (y >= top + h + gap && y < top + 2 * h + gap) {
            soundPlay(SoundFx::Select); goBrands(); return;
          }
          if (y >= top + 2 * (h + gap) && y < top + 3 * h + 2 * gap) {
            runSweep(TvbgMode::Full, nullptr); return;
          }
        }
      } else if (s_screen == Screen::Brands) {
        if (x < 44 && y >= 32 && y < 72) {
          soundPlay(SoundFx::Back); goEntry(); return;
        }
        if (y >= bottom - 42 && y < bottom - 8) {
          if (x >= 14 && x < 76) {
            s_brandPage = (s_brandPage + tvbgBrandPages() - 1) % tvbgBrandPages();
            soundPlay(SoundFx::Move); drawBrands(); return;
          }
          if (x >= 164 && x < 226) {
            s_brandPage = (s_brandPage + 1) % tvbgBrandPages();
            soundPlay(SoundFx::Move); drawBrands(); return;
          }
        }
        const int rows = tvbgBrandRows();
        const int per = rows * 2;
        for (int slot = 0; slot < per; slot++) {
          const int pos = s_brandPage * per + slot;
          if (pos >= s_brandListCount) break;
          const int idx = s_brandList[pos];
          const int cx = 14 + (slot % 2) * 110, cy = 88 + (slot / 2) * 33;
          if (x >= cx && x < cx + 102 && y >= cy && y < cy + 28) {
            runSweep(TvbgMode::Brand, kCommonBrands[idx]);
            return;
          }
        }
      } else { // Result
        if (x >= 20 && x < 220) {
          if (y >= bottom - 104 && y < bottom - 62) {
            runSweep(s_lastMode, s_lastBrand); return;
          }
          if (y >= bottom - 54 && y < bottom - 12) {
            soundPlay(SoundFx::Back); goEntry(); return;
          }
        }
      }
    }
  }
  if (!down) s_touchWasDown = false;
  if (s_screen == Screen::Entry) tvbgRainTick();
  delay(10);
}

} // namespace IRMortalTvBgone
