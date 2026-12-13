#include "ui_theme.h"

#ifndef CLICKDECK_NATIVE_TEST

#include <stdio.h>

namespace clickdeck {

void ui_draw_status_bar(const char* appTitle, const ThemePalette& theme) {
    auto& d = M5Cardputer.Display;
    const auto& st = hal_status();

    d.fillRect(0, 0, kScreenW, kStatusBarH, theme.surface);
    d.drawFastHLine(0, kStatusBarH - 1, kScreenW, theme.border);

    d.setTextSize(1);
    d.setTextColor(theme.accent_amber, theme.surface);
    d.setCursor(4, 4);
    d.print(appTitle ? appTitle : "ClickDeck");

    // Right-aligned badges: [DIM] [WIFI] [SD] [MUTE] [Batt%]
    int16_t rx = kScreenW - 4;

    // Battery bar (18x8)
    rx -= 20;
    uint16_t battCol = st.battery_pct > 25 ? theme.ok : theme.err;
    d.drawRect(rx, 4, 18, 8, theme.muted);
    d.fillRect(rx + 18, 6, 2, 4, theme.muted);
    int16_t fillW = static_cast<int16_t>((st.battery_pct * 14) / 100);
    if (fillW > 0) d.fillRect(rx + 2, 6, fillW, 4, battCol);

    char pctBuf[6];
    snprintf(pctBuf, sizeof(pctBuf), "%u%%", st.battery_pct);
    rx -= (static_cast<int16_t>(strlen(pctBuf)) * 6 + 4);
    d.setTextColor(theme.text, theme.surface);
    d.setCursor(rx, 4);
    d.print(pctBuf);

    // SD icon
    rx -= 16;
    d.setTextColor(st.sd_mounted ? theme.accent_cyan : theme.border, theme.surface);
    d.setCursor(rx, 4);
    d.print("SD");

    // Radio badge
    if (st.radio != RadioBadge::Off) {
        const char* rTxt = "WF";
        uint16_t rCol = theme.accent_cyan;
        if (st.radio == RadioBadge::SoftAp) { rTxt = "AP"; rCol = theme.accent_amber; }
        else if (st.radio == RadioBadge::EspNow) { rTxt = "EN"; rCol = theme.ok; }
        else if (st.radio == RadioBadge::StaConnecting) { rTxt = ".."; rCol = theme.warn; }
        rx -= 16;
        d.setTextColor(rCol, theme.surface);
        d.setCursor(rx, 4);
        d.print(rTxt);
    }

    if (st.audio_muted) {
        rx -= 10;
        d.setTextColor(theme.err, theme.surface);
        d.setCursor(rx, 4);
        d.print("M");
    }

    if (st.dim_mode) {
        rx -= 22;
        d.setTextColor(theme.warn, theme.surface);
        d.setCursor(rx, 4);
        d.print("DIM");
    }
}

void ui_draw_hint_bar(const KeyHint* hints, size_t count, const ThemePalette& theme) {
    auto& d = M5Cardputer.Display;
    const int16_t y = kScreenH - kHintBarH;
    d.fillRect(0, y, kScreenW, kHintBarH, theme.surface);
    d.drawFastHLine(0, y, kScreenW, theme.border);
    d.setTextSize(1);

    int16_t x = 4;
    for (size_t i = 0; i < count && x < kScreenW - 12; ++i) {
        d.setTextColor(theme.accent_amber, theme.surface);
        d.setCursor(x, y + 3);
        d.print(hints[i].key);
        x += static_cast<int16_t>(strlen(hints[i].key)) * 6 + 2;

        d.setTextColor(theme.accent_cyan, theme.surface);
        d.setCursor(x, y + 3);
        d.print(hints[i].label);
        x += static_cast<int16_t>(strlen(hints[i].label)) * 6 + 6;
    }
}

void ui_clear_body(const ThemePalette& theme) {
    M5Cardputer.Display.fillRect(0, kBodyY, kScreenW, kBodyH, theme.bg);
}

void ui_draw_progress(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t pct, const char* label, const ThemePalette& theme) {
    auto& d = M5Cardputer.Display;
    if (pct > 100) pct = 100;
    d.fillRect(x, y, w, h, theme.surface);
    d.drawRect(x, y, w, h, theme.border);
    int16_t fill = static_cast<int16_t>(((w - 4) * pct) / 100);
    if (fill > 0) d.fillRect(x + 2, y + 2, fill, h - 4, theme.accent_amber);
    if (label) {
        d.setTextSize(1);
        d.setTextColor(theme.text, theme.surface);
        d.setCursor(x + 4, y + (h - 8) / 2);
        d.print(label);
    }
}

void ui_draw_toast(const char* msg, uint16_t color, const ThemePalette& theme) {
    auto& d = M5Cardputer.Display;
    const int16_t y = kBodyY + kBodyH - 18;
    d.fillRect(6, y, kScreenW - 12, 15, theme.surface_alt);
    d.drawRect(6, y, kScreenW - 12, 15, color);
    d.setTextSize(1);
    d.setTextColor(color, theme.surface_alt);
    d.setCursor(12, y + 4);
    d.print(msg ? msg : "");
}

}  // namespace clickdeck

#endif
