#include "shared.h"
#include "SettingsStore.h"
// Mortal DIV Mark 1.0.0 new UI: theme colour is GREEN only (Nabin).
// Cyan/yellow are fixed glitch/neon accents, never a user theme.
// Accent-colour setting removed from Settings; stored value ignored.
UiPalette UI = { BG_Dark, FG_Dark, 0x07E1, 0x6FF5, 0x07E1, LINE_Dark, 0x07FF, 0xFFE0, GREEN };
uint16_t uiUniversalColor() { return 0x07FF; } // fixed cyan accent
void applyThemeToPalette(Theme) {
  UI.bg = BG_Dark; UI.fg = FG_Dark; UI.icon = 0x07E1;
  UI.text = 0x6FF5; UI.line = LINE_Dark; UI.accent = 0x07E1;
  UI.lable = 0x07FF; UI.warn = 0xFFE0; UI.ok = GREEN;
}
