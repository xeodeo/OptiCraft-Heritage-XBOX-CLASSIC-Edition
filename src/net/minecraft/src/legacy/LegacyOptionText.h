#pragma once

#include "java/Type.h"
#include <string>

class FontRenderer;

void legacyDrawOptionText(FontRenderer *font, const std::string &text, int_t x, int_t y, int_t color);
void legacyDrawCenteredOptionText(FontRenderer *font, const std::string &text, int_t centerX, int_t y, int_t color);

// Text on the two-line list rows (mods, texture packs, waypoints). The option
// edge turns light grey for these light colours, so every glyph got a pale twin
// one pixel off and the row read as blurred (user 03-12-2026, worst on PS2 at
// 640x448). Always a dark edge here, as on the Legacy buttons.
void legacyDrawListRowText(FontRenderer *font, const std::string &text, int_t x, int_t y, int_t color);
