#pragma once

#include <stdint.h>
#include "ui_palette.h"
#include "hal_adv.h"

#ifndef CLICKDECK_NATIVE_TEST
#include <M5Cardputer.h>

namespace clickdeck {

struct KeyHint {
    const char* key;
    const char* label;
};

void ui_draw_status_bar(const char* appTitle, const ThemePalette& theme = kThemes[0]);
void ui_draw_hint_bar(const KeyHint* hints, size_t count, const ThemePalette& theme = kThemes[0]);
void ui_clear_body(const ThemePalette& theme = kThemes[0]);
void ui_draw_progress(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t pct, const char* label, const ThemePalette& theme = kThemes[0]);
void ui_draw_toast(const char* msg, uint16_t color, const ThemePalette& theme = kThemes[0]);

}  // namespace clickdeck

#endif
